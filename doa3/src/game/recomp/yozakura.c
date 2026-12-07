/* rollback.480: DOA2 Ultimate's Yozakura as DOA3 stage 0x58.
 *
 * The stage's files come from the player's DOA2U datahdd.afs, converted to
 * DOA3's layouts in memory (doa2u_stage.c). This file is the guest side: the
 * names in the T: name table and the stage's file table row, its ground for
 * SetupFloorAndWalls, its load setup and its per-frame update and draw, hand
 * ported from DOA2.xbe's Yozakura code (0x1E3BD0-0x1E7350) onto DOA3's
 * stage engine. The overrides that call in here are in recomp_manual.c.
 * Research and plan: docs/YOZAKURA_PORT.md. Offline only. */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include "gen/recomp_funcs.h"
#include "xbe_layout.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <windows.h>
#include "../dip_switches.h"
#include "../doa2u_stage.h"
#include "../doa2u_xbe.h"
#include "yozakura.h"

void d3d8_screenshot_request(void);
extern uint32_t g_tdata_names;
extern int xbox_path_title_redirect_on(void);
uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);
uint32_t xbox_HeapAlloc(uint32_t size, uint32_t alignment);        /* the low heap: GPU-visible */

/* ── guest addresses (DOA3.1, Ghidra names) ─────────────────────────────── */
#define A_STAGE_BANK_INDEX   0xC59865u   /* StageBankIndex: the slot being drawn */
#define A_STAGE_BANK         0x59D084u   /* StageBank[slot]: stage id */
#define A_LOADED_BY_SLOT     0x299D48u   /* g_awLoadedStageBySlot */
#define A_FILE_IDS_HIGH      0x3027F8u   /* g_awStageFileIDsHigh {tgx, xpr, dat}, ids >= 0x32 */
#define A_SLOT_FILES         0x5A0D70u   /* per slot {xpr, dat, ?} buffers */
#define A_SLOT_DAT           0xC590DCu   /* the dat of the slot (SetupFloorAndWalls) */
#define A_SLOT_OBJS          0x596EA0u   /* stage objects, 0xA00 bytes a slot */
#define A_STORY_STAGES       0x5B1440u   /* the running Story's stage a fight (StoryModeInit 0x76E50; read at 0x73375) */
#define STORY_FIGHTS         7u
#define A_MATRIX_SP          0xA49264u   /* the matrix stack pointer (64-byte entries) */
#define A_WORLD_MATRIX       0x5964B0u

/* The ground block SetupFloorAndWalls (0xDBA40) fills for the floor code. */
#define G_MIN_X   0x9B80E0u
#define G_MAX_X   0x9B80E4u
#define G_CELL    0x9B80E8u
#define G_REF_Y   0x9B80ECu
#define G_BASE    0x9B80F0u
#define G_COUNT_X 0x9B80F4u
#define G_VERTS   0x9B80F8u
#define G_MIN_Z   0x9B80FCu
#define G_COUNT_Z 0x9B8100u
#define G_DEFS    0x9B8104u
#define G_MAX_Z   0x9B8108u
#define G_WALLS   0x9B810Cu
#define G_GRID    0x9B8110u

uint32_t g_stage_rows = 0x29C960u;   /* g_abStageSelectTable (see yozakura.h) */
#define A_STAGE_ORDER        0x9B76C4u   /* g_abStageSelectOrder: the carousel's rows */
#define A_STAGE_COUNT        0x29CA5Au   /* its length, Random included */
#define ROW_RANDOM           0x0Eu
#define ROW_TEMPLATE         0x01u       /* Forest (0x3A): name, preview, map place, flags */

/* g_awMenuSpriteRects (0x3049B8): 0x615 sprites of 12 bytes {u16 x0, y0, x1,
 * y1, texture slot}; a slot is 8 bytes {texture, palette} at 0x5A75A0 +
 * slot * 8 (g_apMenuSpriteTextures, 405 of them). The generated code reads
 * the table through g_sprite_rects; moved with two more sprites, Yozakura's
 * name (0x615) and preview (0x616), whose "slots" are 8 bytes of our own:
 * the slot field is only ever turned into 0x5A75A0 + slot * 8. */
uint32_t g_sprite_rects = 0x3049B8u;
uint32_t g_stage_cams = 0x3EC910u;   /* see yozakura.h */
uint32_t g_stage_rooms = 0x299AD8u;  /* see yozakura.h */
uint32_t g_i3dl2_rooms = 0x2D3EB8u;  /* see yozakura.h */
#define SPRITES              0x615u
#define SPR_NAME             0x615u
#define SPR_PREVIEW          0x616u
#define A_SPRITE_SLOTS       0x5A75A0u

static int s_ok;          /* names set and the file table row points at them */
static int s_test = -1;   /* DOA3_YOZAKURA_STORY: every Story mode fight on Yozakura (testing) */
static unsigned s_frames, s_shots, s_yoz_shots;
static int s_yoz_drawn;   /* Yozakura was drawn this frame */
static uint32_t s_scratch;   /* guest scratch: matrices handed to the draw code */
#define YOZ_SCRATCH_SIZE 0x1000u
static uint32_t s_fx_list;   /* guest: the effects' render list (see fx_begin) */
#define FX_LIST_SIZE     0x200000u
static uint32_t s_refl_hdr;   /* guest: the reflection's texture, depth surface, shader (see river_reflect) */
static uint32_t s_refl_bits;  /* guest, low heap: its colour (256 x 256 x 4) and depth */
static uint32_t s_refl_list;  /* guest: the mirrored scenery's render list */
#define REFL_LIST_SIZE   0x80000u
static unsigned s_live_frames;   /* frames run (yoz_frame) */
#define A_PAUSED         0x5A27A0u   /* 1 in the pause */

static uint32_t f2u(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }
static float u2f(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }

/* DOA3_YOZ_DEBUG (testing): bits that skip parts of the draw. */
#define DBG_BG8      0x01u   /* the ZFUNC ALWAYS ground pieces */
#define DBG_SCENERY  0x02u
#define DBG_PROPS    0x04u
#define DBG_FAR      0x08u
#define DBG_LIT      0x10u
#define DBG_RIVER    0x20u
#define DBG_PETALS   0x40u   /* 0x6D */
#define DBG_FX       0x80u   /* no effects list (falling petals, particles) */
#define DBG_NOFOG    0x400u  /* no fog override */
#define DBG_NOLIGHTS 0x800u  /* no stage / fighter light overrides */
#define DBG_HALFA    0x1000u /* opaque objects drawn at alpha 0.5 */
#define DBG_NOFADES  0x2000u /* no occlusion fades (scenery stays solid) */
#define DBG_GPETALS  0x4000u /* no petals kicked up from the ground */
#define DBG_NOREFL   0x8000u /* no reflection on the river */
#define DBG_NOSIM    0x10000u /* the river's surface stays still */
#define DBG_NOGLOW   0x20000u /* no glow over the frame */
#define DBG_FPETALS  0x40000u /* no falling petals */
static unsigned dbg(void)
{
    static int s_v = -1;
    if (s_v < 0) { const char *v = getenv("DOA3_YOZ_DEBUG"); s_v = v && *v ? (int)strtoul(v, NULL, 0) : 0; }
    return (unsigned)s_v;
}

static int yoz_test(void)
{
    if (s_test < 0) {
        const char *v = getenv("DOA3_YOZAKURA_STORY");
        s_test = v && *v && strcmp(v, "0") ? 1 : 0;
    }
    return s_test;
}

/* Offline only: never in a netplay session, its replays or the title data
 * redirect (the same guard as the DOA2U costumes' when a session lacks them). */
static int yoz_allowed(void)
{
    extern int xbox_path_netplay_profile(void);
    if (xbox_path_title_redirect_on()) return 0;
    if (xbox_path_netplay_profile()) return 0;
    return 1;
}

/* Xbox swizzle (the order NV2A reads a swizzled texture in): the bits of x
 * and y interleaved, x first, while both have bits left. */
static unsigned swizzle(unsigned x, unsigned y, unsigned w, unsigned h)
{
    unsigned r = 0, bit = 0, xb = 1, yb = 1;
    while (xb < w || yb < h) {
        if (xb < w) { if (x & xb) r |= 1u << bit; bit++; xb <<= 1; }
        if (yb < h) { if (y & yb) r |= 1u << bit; bit++; yb <<= 1; }
    }
    return r;
}
/* A texture header as D3DResource_Register (0x1E0900) leaves one: common
 * (refcount 1, type texture), Data the physical address (& 0x3FFFFFF), lock,
 * format {DMA 2, border, 2D, format, 1 level, log2 width, log2 height}. */
static void make_texture(uint32_t res, uint32_t data, unsigned fmt, unsigned lw, unsigned lh)
{
    MEM32(res + 0) = 0x00040001u;
    MEM32(res + 4) = data & 0x3FFFFFFu;
    MEM32(res + 8) = 0;
    MEM32(res + 12) = 0x2Au | (fmt << 8) | (1u << 16) | (lw << 20) | (lh << 24);
    MEM32(res + 16) = 0;
}
/* Yozakura's Stage Select name and preview: DOA2U's own (doa2u_stage.c,
 * from its Stage Select sprites), as two textures of ours and two sprites
 * after DOA3's, named by the row (`row`: +4 name sprite, +6 preview). Left
 * as the template's (Forest's) when the art cannot be read. */
static void stage_select_art(uint32_t row)
{
    static uint8_t name[D2S_NAME_W * D2S_NAME_H], prev[D2S_PREV_W * D2S_PREV_H * 4];
    /* the texels in the low heap, under 64 MB (taken at boot, so near its
     * start): D3DResource_Register (0x1E0900) and this file take a texture's
     * physical address as & 0x3FFFFFF, as the console does, so texels in the
     * high heap (0x05000000+) or the low heap's top (64-80 MB, rb480's first
     * two tries) alias other memory and the sprites draw blank. The
     * headers, slots and sprite table are only read by the CPU. */
    const uint32_t name_at = 0, prev_at = name_at + D2S_NAME_W * D2S_NAME_H,
                   size = prev_at + D2S_PREV_W * D2S_PREV_H * 4;
    uint32_t blk, tex, tab, res0, res1, slot0, slot1, u, v;
    if (!doa2u_stage_select_art(name, prev)) return;
    blk = xbox_HeapAllocHigh(0x80, 16);   /* 2 headers, 2 slots */
    tex = xbox_HeapAlloc(size, 0x1000);
    tab = xbox_HeapAllocHigh((SPRITES + 2) * 12u, 16);
    if (!blk || !tex || !tab || tex + size > 0x04000000u) {
        fprintf(stderr, "[YOZAKURA] stage select art: no memory; Forest's name and preview kept\n");
        fflush(stderr);
        return;
    }
    res0 = blk; res1 = blk + 0x20u; slot0 = blk + 0x40u; slot1 = blk + 0x48u;
    for (v = 0; v < D2S_NAME_H; v++)
        for (u = 0; u < D2S_NAME_W; u++)
            MEM8(tex + name_at + swizzle(u, v, D2S_NAME_W, D2S_NAME_H)) = name[v * D2S_NAME_W + u];
    for (v = 0; v < D2S_PREV_H; v++)
        for (u = 0; u < D2S_PREV_W; u++)
            memcpy((void *)XBOX_PTR(tex + prev_at + swizzle(u, v, D2S_PREV_W, D2S_PREV_H) * 4u),
                   prev + (v * D2S_PREV_W + u) * 4u, 4);
    make_texture(res0, tex + name_at, 0x19 /* A8 */, 8, 4);          /* 256 x 16 */
    make_texture(res1, tex + prev_at, 0x06 /* A8R8G8B8 */, 7, 6);    /* 128 x 64 */
    MEM32(slot0) = res0; MEM32(slot0 + 4) = 0;
    MEM32(slot1) = res1; MEM32(slot1 + 4) = 0;
    /* the sprites: DOA3's 0x615, then ours; the name strip as DOA3's names
     * (149 x 14), the preview as its previews (90 x 64) */
    memcpy((void *)XBOX_PTR(tab), (const void *)XBOX_PTR(g_sprite_rects), SPRITES * 12u);
    MEM16(tab + SPR_NAME * 12u + 0) = 0;  MEM16(tab + SPR_NAME * 12u + 2) = 0;
    MEM16(tab + SPR_NAME * 12u + 4) = 149; MEM16(tab + SPR_NAME * 12u + 6) = 14;
    MEM32(tab + SPR_NAME * 12u + 8) = (uint32_t)((int32_t)(slot0 - A_SPRITE_SLOTS) / 8);   /* the game only computes 0x5A75A0 + slot * 8 */
    MEM16(tab + SPR_PREVIEW * 12u + 0) = 0;  MEM16(tab + SPR_PREVIEW * 12u + 2) = 0;
    MEM16(tab + SPR_PREVIEW * 12u + 4) = 90; MEM16(tab + SPR_PREVIEW * 12u + 6) = 64;
    MEM32(tab + SPR_PREVIEW * 12u + 8) = (uint32_t)((int32_t)(slot1 - A_SPRITE_SLOTS) / 8);
    g_sprite_rects = tab;
    MEM16(row + 4) = (uint16_t)SPR_NAME;
    MEM16(row + 6) = (uint16_t)SPR_PREVIEW;
    fprintf(stderr, "[YOZAKURA] stage select: DOA2U's name and preview as sprites 0x%X / 0x%X (texels at %08X, table moved to %08X)\n",
            SPR_NAME, SPR_PREVIEW, tex, tab);
    fflush(stderr);
}

/* ── the Stage Select flyby: DOA2U's own ────────────────────────────────
 * DOA2U's menu stage scroll (MainMenu::StageScrollTask 0x69E80) shows a
 * stage through camera state 3 (ProcessScriptedAnimationCamera 0x4AE50)
 * running a script from the stage's list (0x63FC90 + stage * 8: {u16 ids,
 * count}; Yozakura, 0x30: script 9, three shots in 30 s). DOA3's Stage
 * Select runs the same system (camera mode 3, 0x33F20), the list from
 * 0x3EC910 (g_stage_cams). The scripts are copied from DOA2.xbe, their
 * opcodes renumbered for DOA3's, and appended to DOA3's script tables
 * (control, then the look-at, position, roll and field-of-view channels:
 * pointers at 0x3DCAFC + 8 * k, which all of DOA3's code reads them
 * through, so the tables move); stage 0x58's entry lists them.
 * The opcodes: DOA3 has no camera shake (2U 15, 16), screen effect (17,
 * the shots' fades) or tag (18), run as its no-op 7; it inserted a vector
 * channel op 7 and a scalar one 6, moving the later ones up by one. */
#define X_CAM_TABLES   0x62E470u   /* {table, count?} x 5 */
#define X_STAGE_CAMS   0x63FC90u
#define X_YOZ_STAGE    0x30u
#define A_CAM_TABLES   0x3DCAFCu
#define FLYBY_MAX_NEW  8
static const uint32_t k_cam_table[5][2] = {   /* DOA3's tables: each runs to the next */
    { 0x3D0260u, 0x3D3C40u }, { 0x3D3C40u, 0x3D7580u }, { 0x3D7580u, 0x3DAED0u },
    { 0x3DAED0u, 0x3DBCD0u }, { 0x3DBCD0u, 0x3DCAF0u } };
static const int8_t k_op_ctrl[20] = { 0, 1, 2, 3, -1, -1, -1, -1, 7, 8, 9, -1, -1, 12, -1, 7, 7, 7, 7, 14 };
static const int8_t k_op_vec[9] = { 0, 1, 2, 3, 4, 5, 6, 8, 9 };
static const int8_t k_op_scl[9] = { 0, 1, 2, 3, 4, 5, 7, 8, 9 };
static uint32_t s_flyby_new[5][FLYBY_MAX_NEW];
static unsigned s_flyby_n[5];
/* DOA2U's script `id` of table k (0: control, 1-4: channel k - 1) copied,
 * renumbered and queued for DOA3's table k; its new id, or -1 */
static int32_t flyby_script(unsigned k, uint32_t id)
{
    uint32_t w[256], n = 0, va, op, len, at;
    const int8_t *map = k == 0 ? k_op_ctrl : k <= 2 ? k_op_vec : k_op_scl;
    const uint32_t ops = k == 0 ? 20u : 9u;
    int32_t ch;
    va = doa2u_xbe_u32(X_CAM_TABLES + k * 8u);
    if (!va || id >= 0x4000u || s_flyby_n[k] >= FLYBY_MAX_NEW) return -1;   /* (the field-of-view table's count reads 0) */
    va = doa2u_xbe_u32(va + id * 4u);
    for (;;) {
        if (n >= 250 || !va || !doa2u_xbe_read(va + n * 4u, &w[n], 4)) return -1;
        op = w[n] & 0xFFFFu; len = w[n] >> 16;
        if (op >= ops) {   /* the end: DOA3's interpreters stop on 15 and 10 */
            w[n++] = 0x00010000u | (k == 0 ? 15u : 10u);
            break;
        }
        if (!len || n + len > 250 || map[op] < 0 || !doa2u_xbe_read(va + n * 4u, &w[n], len * 4u)) {
            fprintf(stderr, "[YOZAKURA] flyby: DOA2U script %u:%u, op %u at +0x%X not converted\n", k, id, op, n * 4u);
            return -1;
        }
        w[n] = (w[n] & 0xFFFF0000u) | (uint32_t)map[op];
        if (k == 0 && op == 13) {   /* start channel w[1] with its script w[2] */
            if (len < 3 || w[n + 1] > 3 || (ch = flyby_script(w[n + 1] + 1u, w[n + 2])) < 0) return -1;
            w[n + 2] = (uint32_t)ch;
        }
        n += len;
    }
    at = xbox_HeapAllocHigh(n * 4u, 16);
    if (!at) return -1;
    memcpy((void *)XBOX_PTR(at), w, n * 4u);
    s_flyby_new[k][s_flyby_n[k]] = at;
    return (int32_t)((k_cam_table[k][1] - k_cam_table[k][0]) / 4u + s_flyby_n[k]++);
}
static uint16_t flyby_u16(uint32_t va) { uint16_t v = 0; doa2u_xbe_read(va, &v, 2); return v; }
static void stage_select_flyby(void)
{
    const uint32_t old_n = 0x4Eu - 0x32u, new_n = D2S_STAGE_ID - 0x32u + 1u;
    uint32_t list, count, tabs[5] = { 0 }, cams, ids, k, i;
    int32_t id[4];
    list = doa2u_xbe_u32(X_STAGE_CAMS + X_YOZ_STAGE * 8u);
    count = doa2u_xbe_u32(X_STAGE_CAMS + X_YOZ_STAGE * 8u + 4u);
    for (k = 0; k < 5; k++)
        if (MEM32(A_CAM_TABLES + k * 8u) != k_cam_table[k][0]) {
            fprintf(stderr, "[YOZAKURA] flyby: DOA3's camera table %u is not where expected; none\n", k);
            return;
        }
    if (!list || count < 1 || count > 4) {
        fprintf(stderr, "[YOZAKURA] flyby: no Yozakura script list in DOA2.xbe; none\n");
        return;
    }
    for (i = 0; i < count; i++)
        if ((id[i] = flyby_script(0, flyby_u16(list + i * 2u))) < 0) {
            fprintf(stderr, "[YOZAKURA] flyby: DOA2U's script %u not converted; none\n", flyby_u16(list + i * 2u));
            return;
        }
    for (k = 0; k < 5; k++) {
        uint32_t n = (k_cam_table[k][1] - k_cam_table[k][0]) / 4u;
        if (!s_flyby_n[k]) continue;
        if (!(tabs[k] = xbox_HeapAllocHigh((n + s_flyby_n[k]) * 4u, 16))) return;
        memcpy((void *)XBOX_PTR(tabs[k]), (const void *)XBOX_PTR(k_cam_table[k][0]), n * 4u);
        memcpy((void *)XBOX_PTR(tabs[k] + n * 4u), s_flyby_new[k], s_flyby_n[k] * 4u);
    }
    cams = xbox_HeapAllocHigh(new_n * 8u, 16);
    ids = xbox_HeapAllocHigh(count * 2u, 16);
    if (!cams || !ids) return;
    for (i = 0; i < count; i++) MEM16(ids + i * 2u) = (uint16_t)id[i];
    memset((void *)XBOX_PTR(cams), 0, new_n * 8u);   /* 0x4E-0x57: no list, DOA3's default */
    memcpy((void *)XBOX_PTR(cams), (const void *)XBOX_PTR(g_stage_cams), old_n * 8u);
    MEM32(cams + (new_n - 1u) * 8u) = ids;
    MEM32(cams + (new_n - 1u) * 8u + 4u) = count;
    for (k = 0; k < 5; k++) if (tabs[k]) MEM32(A_CAM_TABLES + k * 8u) = tabs[k];
    g_stage_cams = cams;
    fprintf(stderr, "[YOZAKURA] stage select: DOA2U's flyby, %u script(s), the first as DOA3's %d\n", count, id[0]);
    fflush(stderr);
}

/* ── the reverb room: DOA2U's ────────────────────────────────────────────
 * DOA3 picks a stage's I3DL2 room (0xE8290: SetI3DL2Listener with the
 * preset at 0x2D3EB8 + room * 0x30, g_i3dl2_rooms) and its slow-motion room
 * (0xE89A0, applied by 0x8ABF0 while the game runs slower) from
 * {room, slow-motion room} rows by stage bank at 0x299AD8 (g_stage_rooms),
 * up to 0x4D; stage 0x58 read past them ({14, 15}: Stone Corridor, a long
 * and loud tail on the voices). DOA2U's row (0x6E3128 + bank * 8,
 * StageWorkReset 0x14C4A0; Yozakura, bank 0x30) names rooms 77 and 151 of
 * its presets (0x6A2558, the same layout); both are copied from the
 * player's DOA2.xbe after DOA3's 51 presets (as 51 and 52), and both
 * tables move. */
#define X_STAGE_ROOMS  0x6E3128u
#define X_ROOMS        0x6A2558u
#define N_ROOMS        51u        /* DOA3's presets: 24 standard, then the game's */
static void stage_rooms(void)
{
    const uint32_t n = D2S_STAGE_ID + 1u;
    uint32_t room[2], rows, presets, k;
    uint8_t p[2][0x30];
    for (k = 0; k < 2; k++) {
        room[k] = doa2u_xbe_u32(X_STAGE_ROOMS + X_YOZ_STAGE * 8u + k * 4u);
        if (room[k] >= 0x400u || !doa2u_xbe_read(X_ROOMS + room[k] * 0x30u, p[k], 0x30u)) {
            fprintf(stderr, "[YOZAKURA] reverb: DOA2U's rooms not read; none\n");
            return;
        }
    }
    rows = xbox_HeapAllocHigh(n * 8u, 16);
    presets = xbox_HeapAllocHigh((N_ROOMS + 2u) * 0x30u, 16);
    if (!rows || !presets) return;
    memcpy((void *)XBOX_PTR(presets), (const void *)XBOX_PTR(g_i3dl2_rooms), N_ROOMS * 0x30u);
    memcpy((void *)XBOX_PTR(presets + N_ROOMS * 0x30u), p, sizeof p);
    memcpy((void *)XBOX_PTR(rows), (const void *)XBOX_PTR(g_stage_rooms), n * 8u);
    MEM32(rows + D2S_STAGE_ID * 8u) = N_ROOMS;
    MEM32(rows + D2S_STAGE_ID * 8u + 4u) = N_ROOMS + 1u;
    g_i3dl2_rooms = presets;
    g_stage_rooms = rows;
    fprintf(stderr, "[YOZAKURA] reverb: DOA2U's rooms %u and %u (slow motion) as %u and %u\n",
            room[0], room[1], N_ROOMS, N_ROOMS + 1u);
    fflush(stderr);
}

/* ── Yozakura's tables, from the player's DOA2.xbe ──────────────────────
 * Read once at setup (doa2u_xbe.h) by their DOA2.xbe addresses; the counts
 * are the loops' in DOA2U's code. */
#define X_LIGHTS             (0x6C9BF8u + 0x30u * 0x140u)   /* stage lights, STAGE_ID_YOZAKURA (0x118570) */
#define X_FOG                (0x6C9318u + 0x30u * 0x20u)    /* fog (0x118C90) */
#define X_FIGHTER_LIGHTS     (0x6CF4B8u + 0x30u * 0x140u)   /* fighter lights in a fight (0x116C30) */
#define X_FIGHTER_LIGHTS_WIN (0x6D4D78u + 0x30u * 0x140u)   /* ... and in win poses */
#define X_BG8                0x74820Cu   /* u16 objects drawn with ZFUNC ALWAYS */
#define X_SCENERY            0x748220u   /* {u16 object, u8 fade (0xFF none), u8} */
#define X_FAR                0x7483B8u   /* u16 objects: sky, mountains, far scenery */
#define X_RIVER_SPHERE       0x74E7E8u   /* x, y, z, r (stage space) */
#define X_PETAL_GROUPS       0x74E7F8u   /* 0x1C bytes a group */
#define X_KICK_BONES         0x74E8D8u   /* u16 bone ids */
#define X_KICK_VY            0x74E8E4u
#define X_KICK_R             0x74E8FCu
#define X_INSTANCES          0x74E918u   /* {x, y, z, int rx, ry, rz} */
#define X_PROP_LIGHTS        0x74E978u   /* per instance 4 lights of 20 dwords */
#define X_INST_LIT_OBJ       0x74EE78u   /* u32 objects */
#define X_WIND               0x7ADAE4u   /* Yozakura's wind block (0x26B130) */
#define X_REFL_OBJS          0x74EEA8u   /* u16 objects the river reflects (0x1E4A00) */
#define X_TREES              0x74EF8Cu   /* the stage props, {x, height, z, radius} x 2 (Yozakura_GetPropCollider 0x1E6AD0) */
#define N_REFL    23
#define N_SCENERY 101
#define N_FAR     35
static uint32_t k_yoz_lights[80], k_yoz_fog[8], k_yoz_fighter_lights[80], k_yoz_fighter_lights_win[80];
static uint32_t k_yoz_prop_lights[4][80];
static uint16_t k_bg8[8], k_far[N_FAR], k_scenery[N_SCENERY][2], k_kick_bone[6];
static float k_river_sphere[4], k_kick_vy[6], k_kick_r[6];
static struct { float x, y, z; int32_t rx, ry, rz; } k_inst[4];
static uint32_t k_inst_lit_obj[4];
static uint16_t k_refl_obj[N_REFL];
static float k_tree[2][4];
static struct { float o[3], spread, vx, vz; uint16_t count, river; } k_pgroup[7];
static struct {
    float bias; float a_amp, a_amp_rand; int a_period, a_period_rand;
    float b_amp; int b_period;
    int el0, az0, el_amp, el_period, az_amp, az_period;
} k_wind;
#define PETALS 890
static uint16_t xu16(uint32_t va) { uint16_t v; doa2u_xbe_read(va, &v, 2); return v; }
static int tables_load(void)
{
    int ok = 1, i;
    uint32_t n = 0;
    ok &= doa2u_xbe_read(X_LIGHTS, k_yoz_lights, sizeof k_yoz_lights);
    ok &= doa2u_xbe_read(X_FOG, k_yoz_fog, sizeof k_yoz_fog);
    ok &= doa2u_xbe_read(X_FIGHTER_LIGHTS, k_yoz_fighter_lights, sizeof k_yoz_fighter_lights);
    ok &= doa2u_xbe_read(X_FIGHTER_LIGHTS_WIN, k_yoz_fighter_lights_win, sizeof k_yoz_fighter_lights_win);
    ok &= doa2u_xbe_read(X_PROP_LIGHTS, k_yoz_prop_lights, sizeof k_yoz_prop_lights);
    ok &= doa2u_xbe_read(X_BG8, k_bg8, sizeof k_bg8);
    ok &= doa2u_xbe_read(X_FAR, k_far, sizeof k_far);
    ok &= doa2u_xbe_read(X_RIVER_SPHERE, k_river_sphere, sizeof k_river_sphere);
    ok &= doa2u_xbe_read(X_KICK_BONES, k_kick_bone, sizeof k_kick_bone);
    ok &= doa2u_xbe_read(X_KICK_VY, k_kick_vy, sizeof k_kick_vy);
    ok &= doa2u_xbe_read(X_KICK_R, k_kick_r, sizeof k_kick_r);
    ok &= doa2u_xbe_read(X_INST_LIT_OBJ, k_inst_lit_obj, sizeof k_inst_lit_obj);
    ok &= doa2u_xbe_read(X_INSTANCES, k_inst, sizeof k_inst);
    ok &= doa2u_xbe_read(X_PETAL_GROUPS, k_pgroup, sizeof k_pgroup);
    ok &= doa2u_xbe_read(X_REFL_OBJS, k_refl_obj, sizeof k_refl_obj);
    ok &= doa2u_xbe_read(X_TREES, k_tree, sizeof k_tree);
    for (i = 0; i < N_SCENERY; i++) {
        const uint8_t *e = (const uint8_t *)doa2u_xbe_at(X_SCENERY + (uint32_t)i * 4u, 4);
        if (!e) { ok = 0; break; }
        k_scenery[i][0] = (uint16_t)(e[0] | e[1] << 8);
        k_scenery[i][1] = e[2];
    }
    k_wind.bias = doa2u_xbe_f32(X_WIND + 0x00);
    k_wind.a_amp = doa2u_xbe_f32(X_WIND + 0x08);
    k_wind.a_period = (int16_t)xu16(X_WIND + 0x0C);
    k_wind.a_amp_rand = doa2u_xbe_f32(X_WIND + 0x10);
    k_wind.a_period_rand = (int16_t)xu16(X_WIND + 0x14);
    k_wind.b_amp = doa2u_xbe_f32(X_WIND + 0x18);
    k_wind.b_period = (int16_t)xu16(X_WIND + 0x1C);
    k_wind.el0 = xu16(X_WIND + 0x1E);
    k_wind.az0 = xu16(X_WIND + 0x20);
    k_wind.el_amp = xu16(X_WIND + 0x22);
    k_wind.el_period = (int16_t)xu16(X_WIND + 0x24);
    k_wind.az_amp = xu16(X_WIND + 0x26);
    k_wind.az_period = (int16_t)xu16(X_WIND + 0x28);
    /* what the code relies on */
    for (i = 0; i < 7; i++) n += k_pgroup[i].count;
    if (n > PETALS || k_wind.a_period <= 0 || k_wind.a_period_rand <= 0 || k_wind.b_period <= 0 ||
        k_wind.el_period <= 0 || k_wind.az_period <= 0 || !(k_river_sphere[3] > 0.0f)) ok = 0;
    for (i = 0; i < 6; i++) if (k_kick_bone[i] >= 23) ok = 0;   /* DOA3's skeleton rows (SKEL_STRIDE / 0x40) */
    for (i = 0; i < N_REFL; i++) if (k_refl_obj[i] >= 0x280u) ok = 0;   /* a slot's 0xA00-byte object table */
    return ok;
}

uint32_t yoz_names_init(uint32_t next, uint32_t max)
{
    static const char *const k_names[2] = { D2S_XPR_NAME, D2S_DAT_NAME };
    uint32_t row = A_FILE_IDS_HIGH + (D2S_STAGE_ID - 0x32u) * 6u, k, rows;
    if (!yoz_allowed()) {
        fprintf(stderr, "[YOZAKURA] netplay or title data redirect: the stage is off\n");
        fflush(stderr);
        return next;
    }
    if (next + 2 > max) {
        fprintf(stderr, "[YOZAKURA] no room in the T: name table (%u of %u)\n", next, max);
        fflush(stderr);
        return next;
    }
    if (!doa2u_stage_imported()) {
        fprintf(stderr, "[YOZAKURA] %s is not in the D_2U folder: the stage is off\n", DOA2U_HDD_NAME);
        fflush(stderr);
        return next;
    }
    if (!doa2u_stage_init()) return next;   /* it says why */
    if (!tables_load()) {
        fprintf(stderr, "[YOZAKURA] its tables could not be read from %s: the stage is off\n", DOA2U_XBE_NAME);
        fflush(stderr);
        return next;
    }
    /* the Stage Select table, moved where it has a 16th row */
    rows = xbox_HeapAllocHigh(16u * 16u, 16);
    s_scratch = xbox_HeapAllocHigh(YOZ_SCRATCH_SIZE, 16);
    s_fx_list = xbox_HeapAllocHigh(FX_LIST_SIZE, 16);
    if (!rows || !s_scratch || !s_fx_list) {
        fprintf(stderr, "[YOZAKURA] could not allocate the stage select table: the stage is off\n");
        fflush(stderr);
        return next;
    }
    /* the river's reflection (river_reflect): without it the river has none */
    s_refl_hdr = xbox_HeapAllocHigh(0x100u, 16);
    s_refl_bits = xbox_HeapAlloc(0x80000u, 0x1000);
    s_refl_list = xbox_HeapAllocHigh(REFL_LIST_SIZE, 16);
    if (!s_refl_hdr || !s_refl_bits || !s_refl_list || s_refl_bits + 0x80000u > 0x04000000u) {
        fprintf(stderr, "[YOZAKURA] could not allocate the river's reflection (%08X %08X %08X): the river has none\n",
                s_refl_hdr, s_refl_bits, s_refl_list);
        s_refl_hdr = 0;
    }
    memcpy((void *)XBOX_PTR(rows), (const void *)XBOX_PTR(0x29C960u), 15u * 16u);
    memcpy((void *)XBOX_PTR(rows + YOZ_STAGE_ROW * 16u), (const void *)XBOX_PTR(0x29C960u + ROW_TEMPLATE * 16u), 16);
    MEM8(rows + YOZ_STAGE_ROW * 16u + 0) = 0;
    MEM8(rows + YOZ_STAGE_ROW * 16u + 1) = (uint8_t)D2S_STAGE_ID;
    MEM8(rows + YOZ_STAGE_ROW * 16u + 2) = (uint8_t)D2S_STAGE_ID;
    MEM8(rows + YOZ_STAGE_ROW * 16u + 3) = (uint8_t)D2S_STAGE_ID;
    g_stage_rows = rows;
    stage_select_art(rows + YOZ_STAGE_ROW * 16u);
    stage_select_flyby();
    stage_rooms();
    for (k = 0; k < 2; k++) {
        char nm[16];
        memset(nm, 0, sizeof nm);
        strncpy(nm, k_names[k], sizeof nm - 1);
        memcpy((void *)XBOX_PTR(g_tdata_names + (next + k) * 16u), nm, 16);
    }
    /* the row was dmy.bin's (ids 0x4E-0x5D are never loaded by the game) */
    MEM16(row + 2) = (uint16_t)(0x8000u | next);
    MEM16(row + 4) = (uint16_t)(0x8000u | (next + 1));
    s_ok = 1;
    fprintf(stderr, "[YOZAKURA] stage 0x%02X: files T:\\%s / T:\\%s (names %u, %u)\n",
            D2S_STAGE_ID, D2S_XPR_NAME, D2S_DAT_NAME, next, next + 1);
    fflush(stderr);
    return next + 2;
}

int yoz_ready(void) { return s_ok; }

/* After 0xCD620 built the carousel (rows, then Random 0x0E): single fights'
 * lists start at row 0 (the Tag list at row 9); Yozakura goes before Random. */
void yoz_stage_list(void)
{
    uint32_t n = MEM8(A_STAGE_COUNT), i;
    static unsigned s_logged;
    if (!s_ok || !dip_get(DIP_YOZAKURA_STAGE) || n < 2 || n > 30) return;
    if (MEM8(A_STAGE_ORDER) != 0 || MEM8(A_STAGE_ORDER + n - 1) != ROW_RANDOM) return;
    for (i = 0; i < n; i++) if (MEM8(A_STAGE_ORDER + i) == YOZ_STAGE_ROW) return;
    MEM8(A_STAGE_ORDER + n - 1) = (uint8_t)YOZ_STAGE_ROW;
    MEM8(A_STAGE_ORDER + n) = (uint8_t)ROW_RANDOM;
    MEM8(A_STAGE_COUNT) = (uint8_t)(n + 1);
    SET_LO8(eax, (uint8_t)(LO8(eax) + 1));   /* the builder returns the stage count */
    if (s_logged++ < 4) {
        fprintf(stderr, "[YOZAKURA] stage select: row 0x%02X added (%u stages and Random)\n", YOZ_STAGE_ROW, n);
        fflush(stderr);
    }
}

static int yoz_current(void)
{
    return s_ok && MEM8(A_STAGE_BANK + MEM8(A_STAGE_BANK_INDEX)) == D2S_STAGE_ID;
}

/* ── ground (SetupFloorAndWalls) ──────────────────────────────────────── */
void yoz_after_floor(void)
{
    uint32_t slot, dat, s0;
    const D2SGround *g = doa2u_stage_ground();
    if (!yoz_current() || !g) return;
    slot = MEM8(A_STAGE_BANK_INDEX);
    dat = MEM32(A_SLOT_DAT + slot * 4u);
    if (!dat || memcmp((const void *)XBOX_PTR(dat), "LNK", 4) || MEM32(dat + 8) < 7) {
        fprintf(stderr, "[YOZAKURA] slot %u: no converted dat (0x%08X); no floor\n", slot, dat);
        fflush(stderr);
        return;
    }
    s0 = dat + MEM32(dat + 0x10);
    MEM32(G_CELL) = f2u(g->cell);
    MEM32(G_REF_Y) = f2u(g->ref_y);
    MEM32(G_MIN_X) = f2u(g->min_x);
    MEM32(G_MIN_Z) = f2u(g->min_z);
    MEM32(G_MAX_X) = f2u(g->max_x);
    MEM32(G_MAX_Z) = f2u(g->max_z);
    MEM32(G_COUNT_X) = g->count_x;
    MEM32(G_COUNT_Z) = g->count_z;
    MEM32(G_WALLS) = g->walls;
    MEM32(G_BASE) = s0;
    MEM32(G_GRID) = s0 + MEM32(s0);
    MEM32(G_VERTS) = s0 + MEM32(s0 + 4);
    MEM32(G_DEFS) = s0 + MEM32(s0 + 8);
}

/* ── lights and fog ───────────────────────────────────────────────────── */
/* DOA2U's per-stage tables, entry STAGE_ID_YOZAKURA (0x30): 4 lights of 20
 * dwords (X_LIGHTS) and the fog {mode, alpha, r, g, b, start, end, density}
 * (X_FOG). DOA3's own tables (0x2BCDE8, 0x2BAE48, for ids 0x32-0x4D) have
 * the same layout. */

/* LoadStageLights (0xBC530, EAX 4 light descs of 0x58 bytes): the copy its
 * ids >= 0x32 path makes (desc dwords 1 and 5 kept). */
int yoz_stage_lights(void)
{
    static const uint8_t to[20] = { 0, 2, 3, 4, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21 };
    uint32_t d = eax, i, k;
    if (!yoz_current() || (dbg() & DBG_NOLIGHTS)) return 0;
    for (i = 0; i < 4; i++)
        for (k = 0; k < 20; k++) MEM32(d + i * 0x58u + to[k] * 4u) = k_yoz_lights[i * 20u + k];
    esp += 4;   /* ret */
    return 1;
}

/* SetStageFog (0xBD830): the stage's fog unless a cutscene (0x598E80 == 3
 * with 0x5B1E40) or the 0xC591BC override supplies one; then ApplyFog
 * (0x180300, which returns for it). */
int yoz_stage_fog(void)
{
    if (!yoz_current() || (MEM8(0x598E80) == 3 && MEM8(0x5B1E40)) || MEM8(0xC591BC) || (dbg() & DBG_NOFOG)) return 0;
    MEM32(0xA49780) = k_yoz_fog[0];
    MEM32(0xA49788) = k_yoz_fog[2];
    MEM32(0xA4978C) = k_yoz_fog[3];
    MEM32(0xA49790) = k_yoz_fog[4];
    MEM32(0xA49794) = k_yoz_fog[5];
    MEM32(0xA49798) = k_yoz_fog[6];
    MEM32(0xA4979C) = k_yoz_fog[7];
    sub_00180300();
    return 1;
}

/* ── load (HandleStageDataLoaded: EDI stage id, EAX slot) ─────────────── */
static void stage_loaded_in_menu(uint32_t id);   /* test autopilot */
int yoz_stage_loaded(void)
{
    uint32_t slot = eax;
    stage_loaded_in_menu(edi);
    if (!s_ok || edi != D2S_STAGE_ID) return 0;
    MEM16(A_LOADED_BY_SLOT + slot * 2u) = (uint16_t)D2S_STAGE_ID;
    fprintf(stderr, "[YOZAKURA] loaded into slot %u (xpr %08X, dat %08X, %u objects)\n", slot,
            MEM32(A_SLOT_FILES + slot * 12u), MEM32(A_SLOT_FILES + slot * 12u + 4),
            MEM32(A_SLOT_FILES + slot * 12u) ? MEM32(MEM32(A_SLOT_FILES + slot * 12u) + 0x18) : 0u);
    fflush(stderr);
    eax = 1;
    esp += 4;   /* ret */
    return 1;
}

/* ── draw ─────────────────────────────────────────────────────────────── */
static void call_push_matrix(void)
{
    uint32_t m = MEM32(A_MATRIX_SP) - 0x40u;
    MEM32(A_MATRIX_SP) = m;
    PUSH32(esp, m); PUSH32(esp, 0); sub_0017C290(); esp += 4;          /* GetTempMatrix(m) */
}
static void call_pop_matrix(void)
{
    uint32_t m = MEM32(A_MATRIX_SP);
    MEM32(A_MATRIX_SP) = m + 0x40u;
    PUSH32(esp, m); PUSH32(esp, 0); sub_0017C240(); esp += 4;          /* SetTempMatrix(m) */
}
static void call_set_matrix(uint32_t m) { PUSH32(esp, m); PUSH32(esp, 0); sub_0017C240(); esp += 4; }
static void call_translate(float x, float y, float z)
{
    PUSH32(esp, f2u(z)); PUSH32(esp, f2u(y)); PUSH32(esp, f2u(x));
    PUSH32(esp, 0); sub_0017C3A0(); esp += 12;
}
static void call_draw_object(uint32_t obj, float a)
{
    if (!obj) return;
    ecx = obj;
    PUSH32(esp, f2u(a)); PUSH32(esp, 0); sub_0017DD20();                 /* thiscall, ret 4 */
}
/* 0x17D900 (EAX the object), what DOA3's stages draw with: materials of
 * alpha word 0 are drawn there and then, under the device's current states,
 * 1 and 3 go to the stage list (0xC58A90, run first at the flush), 2 to the
 * depth-sorted list. So the stage is down before the fighters and their
 * shadows, which land only where it wrote the stencil. */
static void call_draw_stage_object(uint32_t obj)
{
    if (!obj) return;
    eax = obj;
    PUSH32(esp, 0); sub_0017D900();
}

/* ── 2U's work matrix, host side ──────────────────────────────────────── */
/* Row-major, row vectors (v * M), as both games keep it: Translate and the
 * Rotate* calls act on the object's own axes (M = R * M), exactly as
 * DOA2.xbe's RotateWorkMatrixX/Y/Z (0x2852C0/0x2853E0/0x285500) and
 * TranslateWorkMatrix do. Angles are 16-bit (0x10000 a turn). */
typedef struct { float m[16]; } Mat;
static Mat s_w;            /* the work matrix */
static Mat s_stage;        /* stage space: world, then (0, 1, 0) (2U's 0xE34830) */
static unsigned s_mat_next;   /* next scratch matrix this frame */

static void m_copy_from_guest(Mat *d, uint32_t a) { memcpy(d->m, (const void *)XBOX_PTR(a), 64); }
static void w_translate(float x, float y, float z)
{
    int k;
    for (k = 0; k < 4; k++) s_w.m[12 + k] += x * s_w.m[k] + y * s_w.m[4 + k] + z * s_w.m[8 + k];
}
static void sincos16(uint32_t a, float *s, float *c)
{
    double r = (double)(a & 0xFFFFu) * (6.283185307179586 / 65536.0);
    *s = (float)sin(r); *c = (float)cos(r);
}
/* rows i, j: i' = c*i + s*j, j' = c*j - s*i */
static void w_rot_rows(int i, int j, uint32_t a)
{
    float s, c; int k;
    sincos16(a, &s, &c);
    for (k = 0; k < 4; k++) {
        float ri = s_w.m[i * 4 + k], rj = s_w.m[j * 4 + k];
        s_w.m[i * 4 + k] = c * ri + s * rj;
        s_w.m[j * 4 + k] = c * rj - s * ri;
    }
}
static void w_rot_x(uint32_t a) { w_rot_rows(1, 2, a); }
static void w_rot_y(uint32_t a) { w_rot_rows(2, 0, a); }
static void w_rot_z(uint32_t a) { w_rot_rows(0, 1, a); }
static void w_scale(float s)
{
    int k;
    for (k = 0; k < 12; k++) s_w.m[k] *= s;
}
/* The work matrix into DOA3's TempMatrix (through a scratch copy, as
 * SetTempMatrix takes a pointer). */
static void w_apply(void)
{
    uint32_t a = s_scratch + (s_mat_next++ & 31u) * 64u;
    memcpy((void *)XBOX_PTR(a), s_w.m, 64);
    call_set_matrix(a);
}

/* ── draw helpers: 2U's DrawOpaqueObject / DrawObjectEx onto DOA3's ───── */
static uint32_t s_objs;   /* the slot's object table (2U's 0xE3461C) */
static uint32_t obj(uint32_t id) { return MEM32(s_objs + id * 4u); }
static void draw_opaque(uint32_t id)
{
    w_apply();
    if (dbg() & DBG_HALFA) call_draw_object(obj(id), 0.5f);
    else call_draw_stage_object(obj(id));
}
static void draw_alpha(uint32_t id, float a) { if (a > 0.0f) { w_apply(); call_draw_object(obj(id), a); } }
/* Faded objects (2U's DrawObjectEx) go through DrawStageObject, which does
 * not draw: it appends to the frame's last render list (0xAD8A78, run by
 * 0x180730 after the fighters and their shadows), and each object's header
 * keeps its matrix, alpha, lights and the blend factors from their caches
 * (0x1EB068 / 0x1EB06C). Opaque ones (DrawOpaqueObject) are drawn now
 * (call_draw_stage_object), so 2U's states around them apply as they are:
 * the ZFUNC ALWAYS ground decals and the stencil-off far scenery (2U's
 * 0x40368 is NV2A's STENCIL_FUNC_REF, 0x40354 DEPTH_FUNC). */
static void set_rs(uint32_t state, uint32_t v) { ecx = state; edx = v; PUSH32(esp, 0); sub_001DDEB0(); }
#define A_RS_STENCILENABLE 0x1EB164u   /* D3D__RenderState[STENCILENABLE] */
static void set_stencil_enable(uint32_t on) { PUSH32(esp, on); PUSH32(esp, 0); sub_001DECE0(); }   /* stdcall */
static void set_blend(uint32_t src, uint32_t dst)
{
    set_rs(0x40344, src); MEM32(0x1EB068) = src;
    set_rs(0x40348, dst); MEM32(0x1EB06C) = dst;
}

/* ── the camera ───────────────────────────────────────────────────────── */
/* 2U reads the camera's eye (BakEyeVector), its yaw / pitch and the near
 * plane. DOA3 keeps them where its camera setter (0x29E30) puts them for
 * the frame, whatever camera mode is running: the eye (0x59C5B4, 0x5A27BC,
 * 0x596AD8), the target (0x5A26C4, 0x591F58, 0x5964F4), the view and
 * projection it hands D3D (0x598B30, 0x5A2680; its world, 0x5964B0, is
 * the identity) and cos(fov / 2) (0x596A4C, 2U's 0x87D228). */
#define A_EYE_X   0x59C5B4u
#define A_EYE_Y   0x5A27BCu
#define A_EYE_Z   0x596AD8u
#define A_TGT_X   0x5A26C4u
#define A_TGT_Y   0x591F58u
#define A_TGT_Z   0x5964F4u
#define A_VIEW    0x598B30u
#define A_PROJ    0x5A2680u
#define A_COS_HALF_FOV 0x596A4Cu
static float s_eye[3];
static uint32_t s_yaw, s_pitch;   /* 16-bit angles, 2U's 0x877EA4 / 0x87CFAC */
static float s_near_r = 0.6f;     /* 2U: NearPlane / cos(fov / 2) + 0.1 */
static float s_view[16], s_proj[16];
static void camera_update(void)
{
    float t[3], d[3], len, c = u2f(MEM32(A_COS_HALF_FOV));
    s_eye[0] = u2f(MEM32(A_EYE_X)); s_eye[1] = u2f(MEM32(A_EYE_Y)); s_eye[2] = u2f(MEM32(A_EYE_Z));
    t[0] = u2f(MEM32(A_TGT_X)); t[1] = u2f(MEM32(A_TGT_Y)); t[2] = u2f(MEM32(A_TGT_Z));
    memcpy(s_view, (const void *)XBOX_PTR(A_VIEW), 64);
    memcpy(s_proj, (const void *)XBOX_PTR(A_PROJ), 64);
    /* the near plane: zn = -P43 / P33 */
    if (s_proj[10] != 0.0f && c > 0.05f) {
        float zn = -s_proj[14] / s_proj[10];
        if (zn > 0.0f && zn < 10.0f) s_near_r = zn / c + 0.1f;
    }
    /* yaw about Y from +Z, pitch positive looking down (2U's sense: the
     * river shows for pitches 0x301..0x4000) */
    d[0] = t[0] - s_eye[0]; d[1] = t[1] - s_eye[1]; d[2] = t[2] - s_eye[2];
    len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (len > 1e-4f) {
        double fy = -d[1] / len;
        s_yaw = (uint32_t)(int32_t)(atan2(d[0], d[2]) * (65536.0 / 6.283185307179586)) & 0xFFFFu;
        s_pitch = (uint32_t)(int32_t)(asin(fy < -1 ? -1 : fy > 1 ? 1 : fy) * (65536.0 / 6.283185307179586)) & 0xFFFFu;
    }
}
static void to_world(const Mat *m, const float *v, float *o);
/* Core::Graphics::TestSphereVisibility (2U 0x286880): the sphere (world
 * space) against the view frustum's sides and near plane. */
static int sphere_visible(const float *w, float r)
{
    float v[3];
    int k;
    for (k = 0; k < 3; k++) v[k] = w[0] * s_view[k] + w[1] * s_view[4 + k] + w[2] * s_view[8 + k] + s_view[12 + k];
    if (v[2] + r <= 0.0f) return 0;
    if (fabsf(v[0]) * s_proj[0] - v[2] > r * sqrtf(1.0f + s_proj[0] * s_proj[0])) return 0;
    if (fabsf(v[1]) * s_proj[5] - v[2] > r * sqrtf(1.0f + s_proj[5] * s_proj[5])) return 0;
    return 1;
}

/* ── per-frame state (2U's 0xE33C68.. / 0xE34780..) ───────────────────── */
static float s_fade[31];            /* scenery fade alphas (0x748014, stride 0x10) */
static float s_group[8];            /* group weights (0xE347A0..) */
static uint8_t s_group_on[8];       /* their targets (0xE34797..) */
static float s_prop_alpha[4];       /* Yozakura_FadePropAlpha (stride 0xC) */
static float s_inst2_shown;         /* 0xE33C78 */
static Mat s_inst_m[4];             /* 0xE33D70 */
static float s_river;               /* FLOAT_00E347CC: the river's blend */
static int s_river_on;              /* DAT_00E34788 */
static int s_first;                 /* the first frame on the stage: fades jump */

static void state_reset(void)
{
    int i;
    for (i = 0; i < 31; i++) s_fade[i] = 1.0f;
    for (i = 0; i < 8; i++) { s_group[i] = 1.0f; s_group_on[i] = 1; }
    for (i = 0; i < 4; i++) s_prop_alpha[i] = 1.0f;
    s_inst2_shown = 1.0f;
    s_river = 0.0f;
    s_first = 1;
}

/* Yozakura_GetCutscenePhase (0x1E3C50): 3 in a fight (bit 0: the
 * camera-driven group fades run, bit 1: the occlusion fades run). */
static unsigned cutscene_phase(void) { return 3; }

static float approach(float v, int on, float step)
{
    v += on ? step : -step;
    return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
}

/* The group weights part of Yozakura_UpdateVisibilityFades (0x1E54E0). */
static void update_groups(void)
{
    float step = s_first ? 1.0f : 0.02f, ez = s_eye[2];
    int i;
    s_river_on = ez < -8.0f ? 2 : 0;
    /* the river (0xE347CC) shows while the eye is on its side (0xE34788) and
     * its sphere (X_RIVER_SPHERE, stage space) is in view or the camera
     * looks down (pitch 0x301..0x4000) */
    {
        float c[3];
        int on;
        to_world(&s_stage, k_river_sphere, c);
        on = s_river_on && (sphere_visible(c, k_river_sphere[3]) || (s_pitch > 0x300u && s_pitch <= 0x4000u));
        s_river = approach(s_river, on, 0.05f);
    }
    if (!(cutscene_phase() & 1)) {
        for (i = 0; i < 7; i++) { s_group_on[i] = 1; s_group[i] = 1.0f; }
        return;
    }
    if (ez >= -12.0f) {
        s_group_on[3] = 1; s_group_on[1] = 1; s_group_on[0] = 1;
        if (ez >= -6.0f) { s_group_on[2] = 0; s_group_on[4] = 0; s_group_on[5] = 0; }
        else {
            s_group_on[2] = 1; s_group_on[4] = 1; s_group_on[5] = 1;
            if (s_yaw < 0x6800u) s_group_on[3] = 0;
        }
    } else {
        s_group_on[0] = 0; s_group_on[1] = 0; s_group_on[2] = 1;
        s_group_on[3] = 0; s_group_on[4] = 1; s_group_on[5] = 1;
    }
    s_group_on[6] = 0;
    for (i = 0; i < 7; i++) s_group[i] = approach(s_group[i], s_group_on[i], step);
}

/* The occlusion part of Yozakura_UpdateVisibilityFades (0x1E54E0): the
 * dat's section 5 ("PVX", count 0x1F at +0x10, offsets at +0x14) holds 31
 * occluders ("VPL": +8 vertices {count, (x, y, z)...}, +0xC triangles
 * {count, (i0, i1, i2)...}, +0x10 bounding sphere), all relative to their
 * own start and in stage space; fade entry i (0x748010) is occluder i,
 * from 1 down to 0. An occluder fades out while it crosses the line from
 * the eye to a fighter (0x14B4D0: the sphere first, then segment against
 * triangle, 0x2E1C0) or comes within the near plane's reach of the eye
 * (0x14B5E0, point to triangle 0x2E640), and back in otherwise, 0.1 a
 * frame. (2U leaves out a fighter standing in the river.) */
#define A_PLAYERS 0x59CF58u   /* DOA3's Player records, 0x68 bytes, position at +4 */
static void to_world(const Mat *m, const float *v, float *o)
{
    int k;
    for (k = 0; k < 3; k++) o[k] = v[0] * m->m[k] + v[1] * m->m[4 + k] + v[2] * m->m[8 + k] + m->m[12 + k];
}
static void sub3(const float *a, const float *b, float *o) { o[0] = a[0] - b[0]; o[1] = a[1] - b[1]; o[2] = a[2] - b[2]; }
static float dot3(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void cross3(const float *a, const float *b, float *o)
{
    o[0] = a[1] * b[2] - a[2] * b[1]; o[1] = a[2] * b[0] - a[0] * b[2]; o[2] = a[0] * b[1] - a[1] * b[0];
}
static float dist3(const float *a, const float *b) { float d[3]; sub3(a, b, d); return sqrtf(dot3(d, d)); }
/* does the segment p0-p1 cross the triangle? */
static int seg_tri(const float *p0, const float *p1, const float *a, const float *b, const float *c)
{
    float e1[3], e2[3], d[3], h[3], q[3], t0[3], det, u, v, t;
    sub3(b, a, e1); sub3(c, a, e2); sub3(p1, p0, d);
    cross3(d, e2, h);
    det = dot3(e1, h);
    if (det > -1e-8f && det < 1e-8f) return 0;
    sub3(p0, a, t0);
    u = dot3(t0, h) / det;
    if (u < 0.0f || u > 1.0f) return 0;
    cross3(t0, e1, q);
    v = dot3(d, q) / det;
    if (v < 0.0f || u + v > 1.0f) return 0;
    t = dot3(e2, q) / det;
    return t >= 0.0f && t <= 1.0f;
}
/* squared distance from p to the triangle (Ericson, closest point) */
static float pt_tri2(const float *p, const float *a, const float *b, const float *c)
{
    float ab[3], ac[3], ap[3], bp[3], cp[3], r[3], d1, d2, d3, d4, d5, d6, va, vb, vc, v, w, den;
    int k;
    sub3(b, a, ab); sub3(c, a, ac); sub3(p, a, ap);
    d1 = dot3(ab, ap); d2 = dot3(ac, ap);
    if (d1 <= 0.0f && d2 <= 0.0f) { sub3(p, a, r); return dot3(r, r); }
    sub3(p, b, bp); d3 = dot3(ab, bp); d4 = dot3(ac, bp);
    if (d3 >= 0.0f && d4 <= d3) { sub3(p, b, r); return dot3(r, r); }
    vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
        v = d1 / (d1 - d3);
        for (k = 0; k < 3; k++) r[k] = p[k] - (a[k] + v * ab[k]);
        return dot3(r, r);
    }
    sub3(p, c, cp); d5 = dot3(ab, cp); d6 = dot3(ac, cp);
    if (d6 >= 0.0f && d5 <= d6) { sub3(p, c, r); return dot3(r, r); }
    vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
        w = d2 / (d2 - d6);
        for (k = 0; k < 3; k++) r[k] = p[k] - (a[k] + w * ac[k]);
        return dot3(r, r);
    }
    va = d3 * d6 - d5 * d4;
    if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) {
        w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        for (k = 0; k < 3; k++) r[k] = p[k] - (b[k] + w * (c[k] - b[k]));
        return dot3(r, r);
    }
    den = 1.0f / (va + vb + vc);
    v = vb * den; w = vc * den;
    for (k = 0; k < 3; k++) r[k] = p[k] - (a[k] + ab[k] * v + ac[k] * w);
    return dot3(r, r);
}
/* the occluder's triangles: 0 none hit, 1 hit (segment p0-p1, or within r of p0 when p1 is NULL) */
static int occ_hit(uint32_t occ, const float *p0, const float *p1, float r)
{
    uint32_t vb = occ + MEM32(occ + 8), tb = occ + MEM32(occ + 0xC), nv = MEM32(vb), nt = MEM32(tb), i;
    if (nv > 256 || nt > 512) return 0;
    for (i = 0; i < nt; i++) {
        float t[3][3];
        int k;
        for (k = 0; k < 3; k++) {
            uint32_t ix = MEM32(tb + 4 + i * 12u + k * 4u);
            float v[3];
            if (ix >= nv) return 0;
            memcpy(v, (const void *)XBOX_PTR(vb + 4 + ix * 12u), 12);
            to_world(&s_stage, v, t[k]);
        }
        if (p1 ? seg_tri(p0, p1, t[0], t[1], t[2]) : pt_tri2(p0, t[0], t[1], t[2]) < r * r) return 1;
    }
    return 0;
}
static void update_fades(void)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), dat = MEM32(A_SLOT_DAT + slot * 4u), sec, i;
    float rate = s_first ? 1.0f : 0.1f, fp[2][3];
    int p;
    if (!dat || memcmp((const void *)XBOX_PTR(dat), "LNK", 4) || MEM32(dat + 8) < 6) return;
    sec = dat + MEM32(dat + 0x10 + 5 * 4);
    for (p = 0; p < 2; p++) memcpy(fp[p], (const void *)XBOX_PTR(A_PLAYERS + (uint32_t)p * 0x68u + 4u), 12);
    if (yoz_test()) {
        static int s_n;
        if (s_n++ % 600 == 0) {
            float c[3], cl[3];
            uint32_t occ = sec + MEM32(sec + 0x14);
            memcpy(cl, (const void *)XBOX_PTR(occ + 0x10), 12);
            to_world(&s_stage, cl, c);
            fprintf(stderr, "[YOZAKURA] fades: section %08X count %u, occluder 0 at %.1f %.1f %.1f, eye %.1f %.1f %.1f, "
                    "P1 %.2f %.2f %.2f P2 %.2f %.2f %.2f, near %.2f\n", sec, MEM32(sec + 0x10), c[0], c[1], c[2],
                    s_eye[0], s_eye[1], s_eye[2], fp[0][0], fp[0][1], fp[0][2], fp[1][0], fp[1][1], fp[1][2], s_near_r);
            fflush(stderr);
        }
    }
    if (MEM32(sec + 0x10) != 31u) return;
    for (i = 0; i < 31; i++) {
        uint32_t occ = sec + MEM32(sec + 0x14 + i * 4u);
        float c[3], cl[3], r = u2f(MEM32(occ + 0x1C));
        int vis = 1;
        if (!(cutscene_phase() & 2) || (dbg() & DBG_NOFADES)) continue;
        memcpy(cl, (const void *)XBOX_PTR(occ + 0x10), 12);
        to_world(&s_stage, cl, c);
        for (p = 0; p < 2 && vis; p++) {
            /* 0x14B4D0's sphere checks: off the line, or beyond the fighter */
            float d[3], e[3], dd, t, q[3];
            sub3(fp[p], s_eye, d); sub3(c, s_eye, e);
            dd = dot3(d, d);
            t = dd > 0.0f ? dot3(e, d) / dd : 0.0f;
            q[0] = s_eye[0] + d[0] * t; q[1] = s_eye[1] + d[1] * t; q[2] = s_eye[2] + d[2] * t;
            if (dist3(q, c) > r) continue;
            if (dist3(s_eye, fp[p]) + r < dist3(s_eye, c)) continue;
            if (occ_hit(occ, s_eye, fp[p], 0.0f)) vis = 0;
        }
        if (vis && dist3(c, s_eye) <= s_near_r + r && occ_hit(occ, s_eye, NULL, s_near_r)) vis = 0;
        s_fade[i] = approach(s_fade[i], vis, rate);
    }
    if (yoz_test()) {   /* testing: which occluders are faded, on a change */
        static uint32_t s_last = 0;
        static int s_lines;
        uint32_t m = 0;
        for (i = 0; i < 31; i++) if (s_fade[i] < 0.5f) m |= 1u << i;
        if (m != s_last && s_lines < 60) {
            s_lines++;
            fprintf(stderr, "[YOZAKURA] faded occluders %08X (eye %.1f %.1f %.1f, near %.2f, P1 %.1f %.1f %.1f)\n", m,
                    s_eye[0], s_eye[1], s_eye[2], s_near_r, fp[0][0], fp[0][1], fp[0][2]);
            fflush(stderr);
        }
        s_last = m;
    }
}

/* Yozakura_UpdateFadePropAlphas (0x1E5030) and _UpdateFadePropInstances
 * (0x1E66E0): the instance matrices and their weights (groups 4-7). */
static void update_props(void)
{
    float step = s_first ? 1.0f : 0.1f;
    int i;
    /* Yozakura_FadePropAlpha[0..3] (0xE33C60, stride 0xC): instances 0/1
     * follow scenery fades 2*4 / 1*3, 2 hides behind the camera, 3 ramps */
    s_prop_alpha[0] = s_fade[2] * s_fade[4];
    s_prop_alpha[1] = s_fade[1] * s_fade[3];
    s_inst2_shown = (s_eye[0] < -13.0f && s_eye[2] < -24.0f) ? 0.0f : 1.0f;
    s_prop_alpha[2] = s_inst2_shown;
    s_prop_alpha[3] = approach(s_prop_alpha[3], s_eye[0] >= -12.0f, 0.1f);
    for (i = 0; i < 4; i++) {
        int shown = 1;
        s_w = s_stage;
        w_translate(k_inst[i].x, k_inst[i].y, k_inst[i].z);
        w_rot_z((uint32_t)k_inst[i].rz);
        w_rot_y((uint32_t)k_inst[i].ry);
        w_rot_x((uint32_t)k_inst[i].rx);
        s_inst_m[i] = s_w;
        if (cutscene_phase() & 1) {
            float dx = k_inst[i].x - s_eye[0], dz = k_inst[i].z - s_eye[2];
            if (sqrtf(dx * dx + dz * dz) < 6.0f && s_eye[1] > 3.3f) shown = 0;
        }
        s_group[4 + i] = approach(s_group[4 + i], shown, step);
    }
}

/* Yozakura_DrawFadeProps (0x1E44B0), in a fight: per instance its base
 * (0x34; instance 2 only while shown) and its top (0x12), faded by the
 * instance's alpha; then 0x9B with instance 0's. */
static void draw_fade_props(void)
{
    int i;
    set_blend(0x302, 0x303);
    for (i = 0; i < 4; i++) {
        s_w = s_inst_m[i];
        if (i != 2 || s_inst2_shown == 1.0f) draw_opaque(0x34);
        if (s_prop_alpha[i] == 1.0f) draw_opaque(0x12);
        else draw_alpha(0x12, s_prop_alpha[i]);
    }
    s_w = s_stage;
    if (s_prop_alpha[0] == 1.0f) draw_opaque(0x9B);
    else draw_alpha(0x9B, s_prop_alpha[0]);
}

/* Yozakura_DrawFadePropsLit (0x1E4660): each instance under its own 4
 * lights (X_PROP_LIGHTS, 4 sets of 4 lights of 20 dwords), drawn through
 * DOA3's light descs (0x9B3048, 0x58 bytes each: ApplyActiveLight is
 * 0xBBF20, CommitLights 0x180060). */
#define A_LIGHT_DESCS 0x9B3048u
static void apply_lights(const uint32_t *src)
{
    static const uint8_t to[20] = { 0, 2, 3, 4, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21 };
    int i, k;
    for (i = 0; i < 4; i++) {
        for (k = 0; k < 20; k++) MEM32(A_LIGHT_DESCS + i * 0x58u + to[k] * 4u) = src[i * 20 + k];
        PUSH32(esp, (uint32_t)i); PUSH32(esp, 0); sub_000BBF20(); esp += 4;
    }
    PUSH32(esp, 0); sub_00180060();
}
static void draw_fade_props_lit(void)
{
    static uint8_t saved[4 * 0x58];
    int i, k;
    memcpy(saved, (const void *)XBOX_PTR(A_LIGHT_DESCS), sizeof saved);
    set_blend(0x302, 0x303);
    for (i = 0; i < 4; i++) {
        float a = s_group[4 + i] * s_prop_alpha[i];
        apply_lights(k_yoz_prop_lights[i]);
        s_w = s_inst_m[i];
        if (a == 0.0f) continue;
        if (a == 1.0f) { draw_opaque(0x0B); draw_opaque(0x0E); draw_opaque(0x0F); draw_opaque(k_inst_lit_obj[i]); }
        else { draw_alpha(0x0B, a); draw_alpha(0x0E, a); draw_alpha(0x0F, a); draw_alpha(k_inst_lit_obj[i], a); }
    }
    memcpy((void *)XBOX_PTR(A_LIGHT_DESCS), saved, sizeof saved);
    for (k = 0; k < 4; k++) { PUSH32(esp, (uint32_t)k); PUSH32(esp, 0); sub_000BBF20(); esp += 4; }
    PUSH32(esp, 0); sub_00180060();
}

/* LoadFighterLights (0xBC680): DOA3 reads the fighters' lights from
 * 0x2BF0E8 (fights) or 0x2C13E8 (close-ups), (id - 0x32) * 0x140, and
 * special-cases stages 0x34, 0x3D and 0x41 on the way. For Yozakura it
 * runs as stage 0x36 with that stage's two entries holding DOA2U's
 * (0x6CF4B8 / 0x6D4D78, id 0x30), put back as it returns. */
#define FL_PROXY 0x36u
#define FL_FIGHT(id) (0x2BF0E8u + ((id) - 0x32u) * 0x140u)
#define FL_CLOSE(id) (0x2C13E8u + ((id) - 0x32u) * 0x140u)
static uint8_t s_fl_saved[2][0x140];
static int s_fl_on;
void yoz_fighter_lights_enter(void)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX);
    s_fl_on = yoz_current() && !(dbg() & DBG_NOLIGHTS);
    if (!s_fl_on) return;
    memcpy(s_fl_saved[0], (const void *)XBOX_PTR(FL_FIGHT(FL_PROXY)), 0x140);
    memcpy(s_fl_saved[1], (const void *)XBOX_PTR(FL_CLOSE(FL_PROXY)), 0x140);
    memcpy((void *)XBOX_PTR(FL_FIGHT(FL_PROXY)), k_yoz_fighter_lights, 0x140);
    memcpy((void *)XBOX_PTR(FL_CLOSE(FL_PROXY)), k_yoz_fighter_lights_win, 0x140);
    MEM8(A_STAGE_BANK + slot) = (uint8_t)FL_PROXY;
}
void yoz_fighter_lights_leave(void)
{
    if (!s_fl_on) return;
    memcpy((void *)XBOX_PTR(FL_FIGHT(FL_PROXY)), s_fl_saved[0], 0x140);
    memcpy((void *)XBOX_PTR(FL_CLOSE(FL_PROXY)), s_fl_saved[1], 0x140);
    MEM8(A_STAGE_BANK + MEM8(A_STAGE_BANK_INDEX)) = (uint8_t)D2S_STAGE_ID;
    s_fl_on = 0;
}

/* Yozakura_DrawSceneryObjects (0x1E5B40). */
static void draw_scenery(void)
{
    int i;
    uint32_t stencil;
    s_w = s_stage;
    if (!(dbg() & DBG_BG8)) {
        set_rs(0x40354, 0x207);   /* DEPTH_FUNC ALWAYS */
        for (i = 0; i < 8; i++) draw_opaque(k_bg8[i]);
        set_rs(0x40354, 0x203);   /* LEQUAL, DOA3's */
    }
    s_w = s_stage;
    if (!(dbg() & DBG_SCENERY)) for (i = 0; i < N_SCENERY; i++) {
        uint16_t f = k_scenery[i][1];
        float a = f == 0xFF ? 1.0f : s_fade[f];
        if (a < 1.0f) draw_alpha(k_scenery[i][0], a);
        else draw_opaque(k_scenery[i][0]);
    }
    if (!(dbg() & DBG_PROPS)) draw_fade_props();
    /* the far scenery takes no shadows: no stencil (2U also sets its ref 0) */
    stencil = MEM32(A_RS_STENCILENABLE);
    set_stencil_enable(0);
    s_w = s_stage;
    if (!(dbg() & DBG_FAR)) for (i = 0; i < N_FAR; i++) draw_opaque(k_far[i]);
    if (!(dbg() & DBG_LIT)) draw_fade_props_lit();
    /* the river: 0xA9 still, or 0xA8 (the rippling surface) blended in */
    s_w = s_stage;
    w_translate(0.0f, -0.5f, 0.0f);
    if (dbg() & DBG_RIVER) ;
    else if (s_river <= 0.0f) draw_opaque(0xA9);
    else draw_alpha(0xA8, s_river);
    set_stencil_enable(stencil);
}

/* ── wind (DOA2.xbe 0x26B130 / 0x26B810, Yozakura's block X_WIND) ─────── */
/* 2U's stage wind: a strength from two waves plus a bias, along a
 * direction whose elevation and azimuth swing in triangles; each frame's
 * vector goes into a 64-entry ring (0xE5AA40). Yozakura_UpdateTrailChain
 * (0x1E4280) then copies its chain's root into all its entries before
 * setting the root to the ring's newest vector (X and Z times 1.2), so the
 * falling petals read the previous frame's root whatever their band. The
 * gust timers (+0x2A..+0x30) are 0 for Yozakura: it always blows. */
static struct { int a_t, a_period, b_t, el_t, az_t; float a_amp, root[3], used[3]; } s_wind;

static uint32_t s_rng = 0x2D5A1F3u;
static int rnd(void) { s_rng = s_rng * 1103515245u + 12345u; return (int)((s_rng >> 16) & 0x7FFFu); }   /* Core::Math::Random */
static float rndf(void) { return (float)rnd() * (1.0f / 32768.0f); }
static float sin16(int a) { float s, c; sincos16((uint32_t)a, &s, &c); return s; }
static float cos16(int a) { float s, c; sincos16((uint32_t)a, &s, &c); return c; }
/* 0x26B360 type 1: a hump from 0 to amp and back over the period */
static float wind_hump(float amp, int t, int period) { return (cos16((0x10000 / period) * t + 0x8000) + 1.0f) * amp * 0.5f; }
/* 0x26B530: a triangle from -amp/2 to amp/2 and back */
static int wind_tri(int amp, int t, int period)
{
    int half = period / 2;
    if (!half) return 0;
    if (t >= half) t = period - t - 1;
    return (int)(((float)t / (float)half - 0.5f) * (float)amp);
}
static void wind_reset(void)
{
    memset(&s_wind, 0, sizeof s_wind);
    s_wind.a_period = k_wind.a_period + rnd() % k_wind.a_period_rand;
    s_wind.a_amp = rndf() * k_wind.a_amp_rand + k_wind.a_amp;
}
static void wind_step(void)
{
    float s = wind_hump(s_wind.a_amp, s_wind.a_t, s_wind.a_period) + wind_hump(k_wind.b_amp, s_wind.b_t, k_wind.b_period) + k_wind.bias;
    int el, az;
    if (s < 0.0f) s = 0.0f;
    if (++s_wind.a_t >= s_wind.a_period) {
        s_wind.a_t = 0;
        s_wind.a_period = k_wind.a_period + rnd() % k_wind.a_period_rand;
        s_wind.a_amp = rndf() * k_wind.a_amp_rand + k_wind.a_amp;
    }
    if (++s_wind.b_t >= k_wind.b_period) s_wind.b_t = 0;
    el = wind_tri(k_wind.el_amp, s_wind.el_t, k_wind.el_period) + k_wind.el0;
    az = wind_tri(k_wind.az_amp, s_wind.az_t, k_wind.az_period) + k_wind.az0;
    if (++s_wind.el_t >= k_wind.el_period) s_wind.el_t = 0;
    if (++s_wind.az_t >= k_wind.az_period) s_wind.az_t = 0;
    /* the trail chain: the entries take the old root, the root the new vector */
    memcpy(s_wind.used, s_wind.root, sizeof s_wind.used);
    s_wind.root[0] = sin16(az) * cos16(el) * s * 1.2f;
    s_wind.root[1] = sin16(el) * s;
    s_wind.root[2] = cos16(az) * cos16(el) * s * 1.2f;
}

/* ── the effects list ─────────────────────────────────────────────────── */
/* Petals are hundreds of objects a frame and DOA3's render list holds about
 * 760 (0xAD8A78..0xB58A78, 0x2B0 bytes an object), so they are queued by
 * DrawStageObject into a list of their own (its write pointer 0xB58A78
 * pointed there for the while) and run by the list executor right after
 * the frame's opaque list (recomp_manual.c, 0x180730): after the stage and
 * the fighters, as 2U's FlushRenderQueue effect slots run. */
#define A_LIST_END     0xB58A78u   /* the opaque list's write pointer */
#define FX_OBJ_ROOM    0x400u      /* an object header (0x290) and its commands */
void sub_00180730_gen(void);
static uint32_t s_fx_end, s_fx_saved;
static int fx_begin(void)
{
    if (!s_fx_list || (dbg() & DBG_FX)) return 0;
    if (!s_fx_end) s_fx_end = s_fx_list;
    s_fx_saved = MEM32(A_LIST_END);
    MEM32(A_LIST_END) = s_fx_end;
    return 1;
}
static int fx_room(void) { return MEM32(A_LIST_END) + FX_OBJ_ROOM <= s_fx_list + FX_LIST_SIZE; }
/* The next object DrawStageObject takes has a new serial (0xAD38F0), so
 * it starts a header of its own in the opaque list again. */
static void fx_end(void)
{
    s_fx_end = MEM32(A_LIST_END);
    MEM32(A_LIST_END) = s_fx_saved;
}
/* ── the river's reflection ───────────────────────────────────────────── */
/* DOA2U (Yozakura_DrawSurfaceSim 0x1E69F0, run by the effect slot 0x1E6F60
 * between the ground and the river's surface 0xAA) renders the scenery
 * mirrored about y = -6 into a 256x256 target (0x278720) and draws the
 * water, object 0xC4, over the river with it; the target is cleared to
 * alpha river * 0.5, the water's blend. DOA3 has the same pass for its own
 * water (0xE31E0, a block of 0x40 bytes a slot at 0x9BB410, the water's
 * shader per slot at 0x9BB408, declaration and program 0x299F28 /
 * 0x299F40, as DOA2U's 0x7AF0D8 / 0x7AF0F0), so it runs on that: the
 * block is filled for the call with DOA3's callbacks 0xEF2A0 / 0xEF2F0 /
 * 0xEF340, which run ours while s_refl_on (recomp_manual.c). DOA3 mirrors
 * the view (view * T(0, h) * S(1, -1, 1) * T(0, -h)) where DOA2U mirrors
 * the eye (LookAt), and its shader projects the image accordingly. The
 * block's mode 0 draws the fighters after the scenery; DOA2U's flags are
 * 0 (none), so their IsVisible bytes (0x49BA0) are cleared for the call. */
#define A_REFL_BLOCK   0x9BB410u   /* 0x40 bytes a slot */
#define A_REFL_VSH     0x9BB408u   /* the water's vertex shader, a slot */
#define A_WATER_DECL   0x299F28u
#define A_WATER_PROG   0x299F40u
#define A_RS_FRONTFACE 0x1EB16Cu   /* D3D__RenderState[FRONTFACE], read by SetRenderState_CullMode (0x1DE150) */
#define CB_SCENE       0xEF2A0u
#define CB_TARGET      0xEF2F0u
#define CB_TEXTURES    0xEF340u
#define REFL_H         (-6.0f)
static int s_refl_ready = -1;
static int s_refl_on;

/* s_refl_hdr: +0 the target's texture header, +0x20 the depth surface's,
 * +0x40 the water shader's handle, +0x44 a surface pointer. */
static int refl_setup(void)
{
    if (s_refl_ready >= 0) return s_refl_ready;
    s_refl_ready = 0;
    if (!s_refl_hdr) return 0;
    make_texture(s_refl_hdr, s_refl_bits, 0x06 /* A8R8G8B8 */, 8, 8);   /* 256 x 256 */
    /* XGSetSurfaceHeader(256, 256, LIN_D24S8, header, data, pitch), as 0xEFD10 */
    PUSH32(esp, 0x400u); PUSH32(esp, (s_refl_bits + 0x40000u) & 0x3FFFFFFu); PUSH32(esp, s_refl_hdr + 0x20u);
    PUSH32(esp, 0x2Eu); PUSH32(esp, 0x100u); PUSH32(esp, 0x100u);
    PUSH32(esp, 0); sub_001F1193();
    /* CreateVertexShader(declaration, program, &handle, 0) */
    MEM32(s_refl_hdr + 0x40) = 0;
    PUSH32(esp, 0); PUSH32(esp, s_refl_hdr + 0x40u); PUSH32(esp, A_WATER_PROG); PUSH32(esp, A_WATER_DECL);
    PUSH32(esp, 0); sub_001DFDF0();
    fprintf(stderr, "[YOZAKURA] river reflection: target %08X (texels %08X), depth %08X, water shader %08X\n",
            s_refl_hdr, s_refl_bits, s_refl_hdr + 0x20u, MEM32(s_refl_hdr + 0x40));
    fflush(stderr);
    if (!MEM32(s_refl_hdr + 0x40)) return 0;
    s_refl_ready = 1;
    return 1;
}

/* 0xEF2A0's place (DOA2U's 0x1E4A00): the 23 objects of X_REFL_OBJS under
 * the stage's lights, at stage space scaled (1, 0.9, 1), through a render
 * list of their own run there and then (as the effects', fx_begin). The
 * mirror turns the screen winding, so NV2A's front face is flipped for
 * them and D3D's cache of it left alone: SetRenderState_CullMode picks the
 * face to cull from that cache, and so culls the other one. */
int yoz_refl_scene(void)
{
    uint32_t saved_end, end, ff;
    int i, k;
    if (!s_refl_on) return 0;
    ff = MEM32(A_RS_FRONTFACE);
    if (ff != 0x900u && ff != 0x901u) ff = 0x900u;
    set_rs(0x403A0, ff ^ 1u);   /* NV097_SET_FRONT_FACE */
    apply_lights(k_yoz_lights);
    set_blend(0x302, 0x303);
    saved_end = MEM32(A_LIST_END);
    MEM32(A_LIST_END) = s_refl_list;
    for (i = 0; i < N_REFL; i++) {
        if (MEM32(A_LIST_END) + FX_OBJ_ROOM > s_refl_list + REFL_LIST_SIZE) break;
        s_w = s_stage;
        for (k = 0; k < 4; k++) s_w.m[4 + k] *= 0.9f;
        w_apply();
        call_draw_object(obj(k_refl_obj[i]), 1.0f);
    }
    end = MEM32(A_LIST_END);
    MEM32(A_LIST_END) = saved_end;
    if (end != s_refl_list) {
        PUSH32(esp, end);
        eax = s_refl_list;
        PUSH32(esp, 0); sub_00180730_gen();
        esp += 4;
    }
    set_rs(0x403A0, ff);
    esp += 4;   /* ret */
    return 1;
}
/* 0xEF2F0's place: render into our target, with its depth. */
int yoz_refl_target(void)
{
    uint32_t surf;
    if (!s_refl_on) return 0;
    MEM32(s_refl_hdr + 0x44) = 0;
    PUSH32(esp, s_refl_hdr + 0x44u); PUSH32(esp, 0); PUSH32(esp, s_refl_hdr);
    PUSH32(esp, 0); sub_001E0520();                       /* GetSurfaceLevel(texture, 0, &surface) */
    surf = MEM32(s_refl_hdr + 0x44);
    if (surf) {
        PUSH32(esp, s_refl_hdr + 0x20u); PUSH32(esp, surf);
        PUSH32(esp, 0); sub_001DC8E0();                   /* SetRenderTarget(surface, depth) */
        PUSH32(esp, surf); PUSH32(esp, 0); sub_001E08B0(); /* Release */
    }
    esp += 4;   /* ret */
    return 1;
}
/* 0xEF340's place (DOA2U's 0x1E69B0): the target on stage 0, nothing else. */
int yoz_refl_textures(void)
{
    uint32_t k;
    if (!s_refl_on) return 0;
    PUSH32(esp, s_refl_hdr); PUSH32(esp, 0); PUSH32(esp, 0); sub_001DD670();   /* SetTexture(0, target) */
    for (k = 1; k < 4; k++) { PUSH32(esp, 0); PUSH32(esp, k); PUSH32(esp, 0); sub_001DD670(); }
    esp += 4;   /* ret */
    return 1;
}

static void river_reflect(void)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), blk = A_REFL_BLOCK + slot * 0x40u, water, vsh;
    uint8_t blk_saved[0x40], shown[2];
    int f;
    if (!(s_river > 0.0f) || (dbg() & DBG_NOREFL) || !s_objs || !refl_setup()) return;
    water = obj(0xC4);
    if (!water) return;
    memcpy(blk_saved, (const void *)XBOX_PTR(blk), sizeof blk_saved);
    vsh = MEM32(A_REFL_VSH + slot * 4u);
    memset((void *)XBOX_PTR(blk), 0, 0x40);
    MEM32(blk + 0x00) = CB_SCENE;
    MEM32(blk + 0x04) = CB_TARGET;
    MEM32(blk + 0x08) = CB_TEXTURES;
    MEM32(blk + 0x0C) = water;
    MEM32(blk + 0x10) = s_refl_list;            /* the fighters' list (none drawn) */
    MEM32(blk + 0x14) = f2u(REFL_H);            /* the mirror's height and the water's */
    MEM32(blk + 0x18) = f2u(s_river * 0.5f);    /* the target's clear alpha: the water's blend */
    MEM32(blk + 0x1C) = f2u(0.0f);              /* the water's x, z */
    MEM32(blk + 0x20) = f2u(0.0f);
    MEM32(blk + 0x24) = f2u(-73.0f);            /* DOA2U's stencil quad (not drawn in mode 0) */
    MEM32(blk + 0x28) = f2u(18.0f);
    MEM32(blk + 0x2C) = f2u(-30.0f);
    MEM32(blk + 0x30) = f2u(2.5f);
    MEM32(blk + 0x34) = slot;
    MEM32(A_REFL_VSH + slot * 4u) = MEM32(s_refl_hdr + 0x40);
    for (f = 0; f < 2; f++) {
        shown[f] = MEM8(A_PLAYERS + (uint32_t)f * 0x68u + 0x52u);
        MEM8(A_PLAYERS + (uint32_t)f * 0x68u + 0x52u) = 0;
    }
    s_refl_on = 1;
    PUSH32(esp, 0); sub_000E31E0();
    s_refl_on = 0;
    for (f = 0; f < 2; f++) MEM8(A_PLAYERS + (uint32_t)f * 0x68u + 0x52u) = shown[f];
    MEM32(A_REFL_VSH + slot * 4u) = vsh;
    memcpy((void *)XBOX_PTR(blk), blk_saved, sizeof blk_saved);
}

/* After the frame's last list: the river's reflection and water, then the
 * effects (the river's surface 0xAA first, as DOA2U's 0x1E6F60). */
/* Extra effect slot 5 (0x1E6FF0 -> 0x1E6C90): the glow, once the scene is
 * down. DOA2U's post-effect pass (0x2761C0 {3, 3, 0.1, 0.8}, 0x276830):
 * the frame's bright parts (over 0.6: max(0, 2 * (c - 0.1) - 1)) at a third
 * of its size, blurred down and across, added back twice 0.8 (its
 * cutscene 0x1A dims or skips it; the port has no cutscenes). The host
 * runs it (d3d8_post_glow.c), asked for in the push buffer by NOP marker
 * 0xAE: threshold and TFACTOR as the NV2A has them, 8 bits each. */
static void glow(void)
{
    if (dbg() & DBG_NOGLOW) return;
    set_rs(0x40100, 0xAE000000u | (204u << 8) | 26u);   /* 0.8, 0.1 */
}

void yoz_fx_flush(void)
{
    uint32_t end = s_fx_end;
    s_fx_end = s_fx_list;
    /* only in a frame Yozakura was drawn in: the stage bank keeps its id
     * after the fight, through the menus that follow */
    if (!yoz_current() || !s_yoz_drawn) return;
    river_reflect();
    if (s_fx_list && end && end != s_fx_list) {
        PUSH32(esp, end);
        eax = s_fx_list;
        PUSH32(esp, 0); sub_00180730_gen();
        esp += 4;
    }
    glow();
}

/* ── falling petals (0x1E7000, 0x1E3CD0, 0x1E5D20, 0x1E5E50) ──────────── */
/* 7 groups (X_PETAL_GROUPS, 0x1C bytes each): origin, spread, X / Z drift and a
 * count; groups 2, 4 and 5 fall into the river (a floating petal where one
 * lands below -4.8), the others start over below 0.5. Group g's petals are
 * drawn at the group's weight (0xE347A0 + 4g: the visibility pass's
 * camera groups, 4..6 shared with the fade-prop instances as in 2U). */
typedef struct { float o[3], p[3], v[3], fall, wf; uint16_t rx, ry, sx, sy; uint8_t g; } Petal;
static Petal s_pet[PETALS];
static int s_pet_start[8];
/* the river's floating petals (0x1E4AB0 / 0x1E4B80, 32 of them) */
typedef struct { float p[3], vx; int life; uint16_t ry, spin; } Floater;
static Floater s_float[32];

static void petal_respawn(Petal *q)
{
    q->p[0] = (rndf() - 0.5f) + q->o[0];
    q->p[1] = rndf() * 2.0f + q->o[1];
    q->p[2] = (rndf() - 0.5f) + q->o[2];
    q->v[0] = rndf() * k_pgroup[q->g].vx;
    q->v[1] = 0.0f;
    q->v[2] = rndf() * k_pgroup[q->g].vz;
    q->fall = (rndf() * 0.6f + 0.4f) * -0.015f;
    q->wf = rndf() * 0.9f + 0.1f;
    q->rx = (uint16_t)(rnd() << 1); q->ry = (uint16_t)(rnd() << 1);
    q->sx = (uint16_t)(rnd() & 0x7FF); q->sy = (uint16_t)(rnd() & 0x7FF);
}
static void floater_spawn(float x, float z, uint16_t ry)
{
    int i;
    for (i = 0; i < 32; i++) if (s_float[i].life <= 0) {
        Floater *f = &s_float[i];
        f->p[0] = x; f->p[1] = -5.8f; f->p[2] = z;
        f->vx = -0.004f - rndf() * 0.002f;
        f->ry = ry; f->spin = (uint16_t)(rnd() & 0xFF);
        f->life = 1;
        return;
    }
}
static void petals_step(void)
{
    int g, i;
    for (g = 0; g < 7; g++) {
        if (s_group[g] == 0.0f) continue;
        for (i = s_pet_start[g]; i < s_pet_start[g + 1]; i++) {
            Petal *q = &s_pet[i];
            q->p[0] += q->wf * s_wind.used[0] + q->v[0];
            q->p[1] += q->fall + q->v[1];
            q->p[2] += q->wf * s_wind.used[2] + q->v[2];
            q->rx = (uint16_t)(q->rx + q->sx); q->ry = (uint16_t)(q->ry + q->sy);
            if (!k_pgroup[g].river) { if (q->p[1] < 0.5f) petal_respawn(q); }
            else if (q->p[1] < -4.8f) { floater_spawn(q->p[0], q->p[2], q->ry); petal_respawn(q); }
        }
    }
}
static void petals_reset(void)
{
    int g, i, n = 0;
    for (g = 0; g < 7; g++) {
        s_pet_start[g] = n;
        for (i = 0; i < k_pgroup[g].count; i++, n++) {
            Petal *q = &s_pet[n];
            q->g = (uint8_t)g;
            q->o[0] = (rndf() - 0.5f) * k_pgroup[g].spread + k_pgroup[g].o[0];
            q->o[1] = (rndf() - 0.5f) * 2.0f + k_pgroup[g].o[1];
            q->o[2] = (rndf() - 0.5f) * k_pgroup[g].spread + k_pgroup[g].o[2];
            petal_respawn(q);
        }
    }
    s_pet_start[7] = n;
    memset(s_float, 0, sizeof s_float);
    wind_reset();
    for (i = 0; i < 120; i++) petals_step();
}
static void floaters_step(void)
{
    int i;
    for (i = 0; i < 32; i++) {
        Floater *f = &s_float[i];
        if (f->life <= 0) continue;
        f->ry = (uint16_t)(f->ry + f->spin);
        f->p[0] += f->vx;
        if (++f->life > 3000) f->life = -1;
    }
}
/* ── petals kicked up from the ground (0x1E3E60, 0x1E3F70, 0x1E6500,
 * 0x1E5FA0, 0x1E6370, 0x1E41E0) ─────────────────────────────────────────── */
/* Six bones a fighter (X_KICK_BONES; DOA2U's first 15 bone
 * ids are DOA3's, as the costume converter has it) keep a 10-frame history
 * of their world position and how far each moved over the 9 frames before.
 * A bone low over the ground (under its height + 0.5) that moved more than
 * 0.8 kicks up 2 petals around it (object 0x70; a pool of 128): thrown
 * along the bone's motion, they spin, fall and settle flat on the ground,
 * where they stay until out of view. DOA3's bones are the skeleton
 * matrices its shadow pass reads (0x51330): 0x590850 + 0x5C0 a fighter,
 * 0x40 a bone, the position in the last row; a fighter is shown while
 * byte +0x52 of its Player record is set. */
#define A_SKELETONS 0x590850u
#define SKEL_STRIDE 0x5C0u
typedef struct { float p[3], v[3], grav, damp; uint16_t rx, ry, sx, sy; int life; } GPetal;
static GPetal s_gp[128];
static struct { float p[4]; } s_bh[2][6][10];   /* x, y, z, moved */
static int s_bh_at;
/* Battle::Stages::Ground::SampleHeight: DOA3's 0xDBE20 (cdecl x, z; ST0) */
static float ground_height(float x, float z)
{
    float h;
    PUSH32(esp, f2u(z)); PUSH32(esp, f2u(x));
    PUSH32(esp, 0); sub_000DBE20();
    h = (float)g_fp_stack[g_fp_top & 7]; g_fp_top++;
    esp += 8;
    return h;
}
static int fighter_shown(int f) { return MEM8(A_PLAYERS + (uint32_t)f * 0x68u + 0x52u) != 0; }
static void bone_pos(int f, int b, float *o)
{
    memcpy(o, (const void *)XBOX_PTR(A_SKELETONS + (uint32_t)f * SKEL_STRIDE + (uint32_t)b * 0x40u + 0x30u), 12);
}
static void bones_reset(void)
{
    int f, j, k;
    s_bh_at = 0;
    for (f = 0; f < 2; f++)
        for (j = 0; j < 6; j++) {
            float b[3];
            bone_pos(f, k_kick_bone[j], b);
            for (k = 0; k < 10; k++) memcpy(s_bh[f][j][k].p, b, 12);
        }
}
static void bones_record(void)
{
    int f, j;
    if (++s_bh_at > 9) s_bh_at = 0;
    for (f = 0; f < 2; f++)
        for (j = 0; j < 6; j++) {
            float *e = s_bh[f][j][s_bh_at].p;
            bone_pos(f, k_kick_bone[j], e);
            if (fighter_shown(f)) e[3] = dist3(e, s_bh[f][j][(s_bh_at + 1) % 10].p);
        }
}
static void gpetals_clear(void)
{
    int i;
    for (i = 0; i < 128; i++) s_gp[i].life = -1;
}
static float clampf(float v, float lim) { return v > lim ? lim : v < -lim ? -lim : v; }
static void gpetals_spawn(int k, const float *pos, float *vel)
{
    float r = k_kick_r[k];
    int i, n = 0;
    for (i = 0; i < 128; i++) {
        GPetal *q = &s_gp[i];
        float d[3], len, f;
        if (q->life >= 1) continue;
        q->p[0] = (rndf() - 0.5f) * 0.7f + pos[0];
        q->p[2] = (rndf() - 0.5f) * 0.7f + pos[2];
        q->p[1] = ground_height(q->p[0], q->p[2]) - 1.0f;
        q->rx = 0;
        q->ry = (uint16_t)(rnd() << 1);
        d[0] = q->p[0] - pos[0]; d[1] = 0.0f; d[2] = q->p[2] - pos[2];
        len = sqrtf(d[0] * d[0] + d[2] * d[2]);
        if (len > 0.0f) { f = 1.0f / (len * 15.0f); d[0] *= f; d[2] *= f; }
        if (vel[1] < 0.0f) vel[1] = -vel[1];
        f = (r - (len < r ? len : r)) / r;
        q->v[0] = (vel[0] + d[0]) * f;
        q->v[1] = vel[1] * f * 2.0f;
        q->v[2] = (vel[2] + d[2]) * f;
        if (rnd() % 10 == 0) {
            q->v[0] = clampf(q->v[0], 0.12f); q->v[2] = clampf(q->v[2], 0.12f);
            if (q->v[1] > 0.06f) q->v[1] = 0.06f;
        } else {
            q->v[0] = clampf(q->v[0], 0.08f); q->v[2] = clampf(q->v[2], 0.08f);
            if (q->v[1] > 0.025f) q->v[1] = 0.025f;
        }
        q->grav = (rndf() * 0.7f + 0.3f) * -0.00035f;
        q->damp = rndf() * 0.05f + 0.9f;
        if (rnd() % 20 == 0) { q->sx = (uint16_t)(rnd() % 0x7FF + 0x600); q->sy = (uint16_t)(rnd() % 0x7FF + 0x600); }
        else { q->sx = (uint16_t)(rnd() % 0x7FF); q->sy = (uint16_t)(rnd() % 0x7FF); }
        q->life = rnd() % 3 - (int)((1.0f - f) * -2.0f) + 6000;
        if (++n > 1) return;
    }
}
static void gpetals_kick(void)
{
    int f, j;
    for (f = 0; f < 2; f++) {
        if (!fighter_shown(f)) continue;
        for (j = 0; j < 6; j++) {
            const float *c = s_bh[f][j][s_bh_at].p, *o = s_bh[f][j][(s_bh_at + 1) % 10].p;
            float v[3], pos[3];
            if (!(c[1] < ground_height(c[0], c[2]) + 0.5f && c[3] > 0.8f)) continue;
            v[0] = clampf(c[0] - o[0], 0.05f);
            v[1] = c[1] - o[1];
            if (v[1] > 0.0f) { if (v[1] > 0.05f) v[1] = 0.05f; }
            else if (v[1] > -0.075f) v[1] = -0.075f;
            v[1] *= k_kick_vy[j];
            v[2] = clampf(c[2] - o[2], 0.05f);
            memcpy(pos, c, 12);
            gpetals_spawn(j, pos, v);
        }
    }
}
static void gpetals_step(void)
{
    int i;
    for (i = 0; i < 128; i++) {
        GPetal *q = &s_gp[i];
        float g, w[3];
        if (q->life < 0) continue;
        if (q->life == 7) {   /* settled: stays while in view */
            to_world(&s_stage, q->p, w);
            if (!sphere_visible(w, 0.1f)) q->life = -1;
            continue;
        }
        if (q->life >= 6000) { q->life--; continue; }
        q->p[0] += q->v[0]; q->p[1] += q->v[1]; q->p[2] += q->v[2];
        g = ground_height(q->p[0], q->p[2]) - 0.98f;
        q->v[1] += q->grav;
        if (q->v[1] > 0.0f) q->v[1] *= q->damp;
        q->v[0] *= q->damp; q->v[2] *= q->damp;
        if (g <= q->p[1]) { q->rx = (uint16_t)(q->rx + q->sx); q->ry = (uint16_t)(q->ry + q->sy); }
        else {
            q->p[1] = g;
            q->rx = (q->rx > 0x4000u && q->rx <= 0xBFFFu) ? 0x8000u : 0u;
            q->life = 7;
        }
    }
}
static void draw_gpetals(void)
{
    int i;
    set_blend(0x302, 0x303);
    for (i = 0; i < 128 && fx_room(); i++) {
        const GPetal *q = &s_gp[i];
        if (q->life <= 0) continue;
        s_w = s_stage;
        w_translate(q->p[0], q->p[1], q->p[2]);
        w_rot_y(q->ry);
        w_rot_x(q->rx);
        draw_alpha(0x70, 1.0f);
    }
}

/* ── the stage props: the two cherry trees ───────────────────────────────
 * DOA2U's stages declare props through an interface (0x6E3480 by stage:
 * count, collider, inactive, impact); DOA3 kept the system as per-stage
 * switches (0xE8DC0, 0xE8E60, 0xE8F60, 0xE8FD0), which Forest's 0x30 trees
 * use. Yozakura's (0x74EF7C) are the two trunks: upright cylinders (DOA3's
 * collider: base x, ground height, z, radii +0x10 / +0x18, height +0x14).
 * DOA3's fighter code does the rest as for Forest: the trunks block, can be
 * thrown and slammed into (the prop index at 0x9B2458, DOA2U's 0xDF38DC),
 * and a slam calls the impact, which starts that tree's blossom shower
 * (Yozakura_OnPropImpact 0x1E6B60): 128 blossoms (0x1E5100) in a disc of 3
 * around the trunk, 3.5-5 up, drifting with petal group 1 or 2's wind,
 * spinning down (0x1E6B80) and settling flat; once all are down they fade
 * out at 0.005 a frame (Yozakura_UpdateAndDraw 0x1E7350), drawn as the
 * kicked-up petals (0x1E52D0: object 0x70). */
typedef struct { float p[3], v[3], g; uint16_t rx, ry, sx, sy; int on; } Blossom;
static Blossom s_bl[128];
static int s_bl_state = -1, s_bl_tree;   /* -1 none, 0 start, 1 falling, 2 fading */
static float s_bl_alpha;
int yoz_props_on(void) { return yoz_current() && k_tree[0][3] > 0.0f; }
int yoz_prop_count(void) { return yoz_props_on() ? 2 : -1; }
int yoz_prop_collider(unsigned i, uint32_t out)
{
    float x, z;
    if (!yoz_props_on()) return 0;
    MEM32(out + 0x24) = 0;
    if (i >= 2) { eax = 0; return 1; }
    x = k_tree[i][0]; z = k_tree[i][2];
    MEM32(out + 0x20) = 0;
    MEMF(out + 0x00) = x;
    MEMF(out + 0x04) = ground_height(x, z);
    MEMF(out + 0x08) = z;
    MEMF(out + 0x10) = k_tree[i][3];
    MEMF(out + 0x14) = k_tree[i][1];
    MEMF(out + 0x18) = k_tree[i][3];
    eax = 1;
    return 1;
}
int yoz_prop_impact(unsigned i)
{
    if (!yoz_props_on()) return 0;
    if (i < 2) { s_bl_tree = (int)i; s_bl_state = 0; }
    {   static unsigned s_n;
        if (s_n++ < 32) {
            fprintf(stderr, "[YOZAKURA] prop %u hit (fighter %u): blossom shower\n", i, ecx);
            fflush(stderr);
        }
    }
    return 1;
}
static void blossoms_start(void)
{
    const int t = s_bl_tree, g = t ? 2 : 1;
    int i;
    for (i = 0; i < 128; i++) {
        Blossom *q = &s_bl[i];
        int a = rnd() << 1;
        float d = rndf() * 3.0f;
        q->p[0] = cos16(a) * d + k_tree[t][0];
        q->p[1] = rndf() * 1.5f + 3.5f;
        d = rndf() * 3.0f;
        q->p[2] = sin16(a) * d + k_tree[t][2];
        q->v[0] = rndf() * k_pgroup[g].vx * 0.5f;
        q->v[1] = rndf() * -0.001f - 0.005f;
        q->v[2] = rndf() * k_pgroup[g].vz * 0.5f;
        q->g = (rndf() * 0.7f + 0.3f) * -0.0001f;
        q->rx = (uint16_t)(rnd() << 1);
        q->ry = (uint16_t)(rnd() << 1);
        q->sx = (uint16_t)(rnd() % 0xFFF);
        q->sy = (uint16_t)(rnd() % 0xFFF);
        q->on = 1;
    }
    s_bl_state = 1;
    s_bl_alpha = 1.0f;
    if (yoz_test()) {
        fprintf(stderr, "[YOZAKURA] blossom shower from tree %d (%.2f, %.2f): first at %.2f %.2f %.2f v %.4f %.4f %.4f\n", t,
                k_tree[t][0], k_tree[t][2], s_bl[0].p[0], s_bl[0].p[1], s_bl[0].p[2], s_bl[0].v[0], s_bl[0].v[1], s_bl[0].v[2]);
        fflush(stderr);
    }
}
static void blossoms_step(void)
{
    int i, any = 0;
    for (i = 0; i < 128; i++) {
        Blossom *q = &s_bl[i];
        float gh;
        if (!q->on) continue;
        any = 1;
        q->p[1] += q->v[1];
        q->p[0] += q->v[0];
        q->p[2] += q->v[2];
        q->v[1] += q->g;
        gh = ground_height(q->p[0], q->p[2]) - 0.98f;
        if (gh <= q->p[1]) { q->rx = (uint16_t)(q->rx + q->sx); q->ry = (uint16_t)(q->ry + q->sy); }
        else {
            q->p[1] = gh;
            q->rx = (q->rx < 0x4001u || q->rx > 0xBFFFu) ? 0u : 0x8000u;
            q->on = 0;
        }
    }
    if (!any) s_bl_state = 2;
}
static void blossoms_update(int live)
{
    /* DOA3_YOZTEST_SHOWER=1 (testing): a shower every 10 s, the trees in turn */
    static int s_test = -1;
    static unsigned s_t;
    if (s_test < 0) { const char *v = getenv("DOA3_YOZTEST_SHOWER"); s_test = v && *v == '1' && yoz_test(); }
    if (s_test && live && ++s_t % 600 == 60) { s_bl_tree = (int)(s_t / 600 % 2); s_bl_state = 0; }
    if (s_bl_state == 0) blossoms_start();
    else if (s_bl_state == 1) { if (live) blossoms_step(); }
    else if (s_bl_state == 2 && s_bl_alpha > 0.0f && (s_bl_alpha -= 0.005f) < 0.0f) s_bl_state = -1;
}
static void draw_blossoms(void)
{
    int i;
    if (s_bl_state != 1 && s_bl_state != 2) return;
    set_blend(0x302, 0x303);
    for (i = 0; i < 128 && fx_room(); i++) {
        const Blossom *q = &s_bl[i];
        s_w = s_stage;
        w_translate(q->p[0], q->p[1], q->p[2]);
        w_rot_y(q->ry);
        w_rot_x(q->rx);
        draw_alpha(0x70, s_bl_alpha);
    }
}

/* 0x286620 (0.002, 0.0001, object 0xAA): the river's surface flows, its
 * texture coordinates moved on a frame. A registered object's stream k is
 * a D3D vertex buffer at +0x14 + 16k ({Common, Data, Lock}; DOA3's
 * 0x17E9A0 binds it), its count at +0x10 + 16k; the coordinates sit after
 * position and normal (stream 0, 0x20 a vertex) or position and colour
 * (stream 2, DOAU's 1, 0x18). The host checks vertex data before reusing a
 * cached mesh, so the change shows. */
static void scroll_uv(uint32_t o, float du, float dv)
{
    static const uint32_t uv_at[4] = { 0x18, 0, 0x10, 0 }, stride[4] = { 0x20, 0, 0x18, 0 };
    uint32_t k, i;
    if (!o) return;
    for (k = 0; k < 4; k += 2) {
        uint32_t nv = MEM32(o + 0x10 + 16 * k), res = MEM32(o + 0x14 + 16 * k), data;
        if (!nv || !res || nv > 0x10000u) continue;
        data = MEM32(res + 4) & 0x03FFFFFFu;
        if (yoz_test()) {
            static int s_logged;
            if (!s_logged++) {
                fprintf(stderr, "[YOZAKURA] river uv: object %08X stream %u: %u vertices, buffer %08X {%08X %08X}\n",
                        o, k, nv, res, MEM32(res), MEM32(res + 4));
                fflush(stderr);
            }
        }
        if (!data) continue;
        for (i = 0; i < nv; i++) {
            uint32_t v = data + i * stride[k] + uv_at[k];
            MEM32(v) = f2u(u2f(MEM32(v)) + du);
            MEM32(v + 4) = f2u(u2f(MEM32(v + 4)) + dv);
        }
    }
}

/* ── the river's surface (Yozakura_SetupSlotSurfaceSim 0x1E4860,
 * Yozakura_ResetSurfaceSim 0x1E68E0, Yozakura_AddRandomRiverImpulse
 * 0x1E4950, 0x278000, 0x2784E0) ──────────────────────────────────────────
 * The water (object 0xC4) ripples: a hexagonal grid of heights, one node a
 * vertex, from the dat. Its top table: +4 the node count (node 0 is none),
 * +8 a lookup grid (z0, dz, rows, then each row's offset: x0, dx, count,
 * node or -1 each), +0xC the nodes (16 bytes: 6 neighbours, 0 none, then
 * the offset in +0x10's block of a -1-ended list of vertex offsets, of
 * which 2U writes the first). The converted dat keeps 2U's sections 1-5 as
 * its sections 1-5. A frame: every 5th frame a node at random over the
 * river is pushed to -0.05; with no fighter shown, 1 in 128 frames a random
 * node to -1; each node's speed = speed * 0.995 + (sum of neighbours - 6 *
 * height) * 0.01 + height * -0.00005, then height += speed; the normals
 * (0, 1, 0) plus two triangles' sums a node (2U's own winding, the second
 * with y negative), unnormalised, go into the water's vertices (+0xC),
 * which DOA3's water shader bends the reflection with. */
#define SIM_MAX 4096
static struct { uint32_t dat, grid, grid_n; int n, ok; } s_sim;
static float s_sim_h[SIM_MAX + 1], s_sim_v[SIM_MAX + 1], s_sim_nrm[SIM_MAX + 1][3];
static uint16_t s_sim_nbr[SIM_MAX][6];
static uint32_t s_sim_voff[SIM_MAX];
static unsigned s_sim_count;   /* DAT_00E34780: live frames since the stage's init */

static void sim_reset(void)
{
    int i;
    memset(s_sim_h, 0, sizeof s_sim_h); memset(s_sim_v, 0, sizeof s_sim_v);
    for (i = 1; i < s_sim.n; i++) s_sim_h[i] = (rndf() * 2.0f - 1.0f) * 0.01f;   /* 0x277F60 */
    s_sim_count = 0;
}
/* the dat's sections 1-4, read once a dat */
static int sim_setup(void)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), dat = MEM32(A_SLOT_DAT + slot * 4u), sec[6], i, k;
    if (dat == s_sim.dat) return s_sim.ok;
    s_sim.dat = dat; s_sim.ok = 0; s_sim.n = 0;
    if (!dat || memcmp((const void *)XBOX_PTR(dat), "LNK", 4) || MEM32(dat + 8) < 6) goto bad;
    for (k = 1; k < 6; k++) sec[k] = MEM32(dat + 0x10 + 4 * k);
    for (k = 1; k < 5; k++) if (sec[k] > sec[k + 1]) goto bad;
    s_sim.n = (int)MEM32(dat + sec[1]);
    if (s_sim.n < 2 || s_sim.n > SIM_MAX || sec[4] - sec[3] < (uint32_t)s_sim.n * 16u) goto bad;
    for (i = 1; i < (uint32_t)s_sim.n; i++) {
        uint32_t c = dat + sec[3] + i * 16u, p = MEM32(c + 12);
        for (k = 0; k < 6; k++) {
            s_sim_nbr[i][k] = MEM16(c + 2 * k);
            if (s_sim_nbr[i][k] >= (uint32_t)s_sim.n) goto bad;
        }
        if (p + 4 > sec[5] - sec[4]) goto bad;
        s_sim_voff[i] = MEM32(dat + sec[4] + p);
    }
    s_sim.grid = dat + sec[2]; s_sim.grid_n = sec[3] - sec[2];
    s_sim.ok = 1;
    sim_reset();
    if (0) {
bad:
        fprintf(stderr, "[YOZAKURA] river surface: dat %08X not as expected (%d nodes), the water stays still\n", dat, s_sim.n);
        fflush(stderr);
        s_sim.n = 0;
        return 0;
    }
    fprintf(stderr, "[YOZAKURA] river surface: %d nodes\n", s_sim.n - 1);
    fflush(stderr);
    return 1;
}
/* 0x278540: the entry of a (start, step, count, entries...) line nearest v */
static int sim_pick(uint32_t line, float v, uint32_t *out)
{
    float v0 = u2f(MEM32(line)), d = u2f(MEM32(line + 4)), t, f;
    uint32_t cnt = MEM32(line + 8);
    int i;
    if (!(v0 - d * 0.5f < v) || !(v < (float)cnt * d + v0 + d * 0.5f) || !cnt) return 0;
    t = (v - v0) / d;
    f = floorf(t);
    i = (int)f + (t - f >= 0.5f);
    if (i > (int)cnt - 1) i = (int)cnt - 1;
    if (i < 0) i = 0;
    *out = line + 12u + 4u * (uint32_t)i;
    return 1;
}
static int sim_lookup(float x, float z)
{
    uint32_t g = s_sim.grid, e, row, end = s_sim.grid + s_sim.grid_n, n;
    if (s_sim.grid_n < 12 || !sim_pick(g, z, &e) || e + 4 > end) return -1;
    row = g + MEM32(e);
    if (row < g || row + 12 > end || !sim_pick(row, x, &e) || e + 4 > end) return -1;
    n = MEM32(e);
    return n < (uint32_t)s_sim.n ? (int)n : -1;
}
static void sim_tri(int i, int a, int b, float nx, float ny, float nz)
{
    int k, at[3] = { i, a, b };
    for (k = 0; k < 3; k++) { s_sim_nrm[at[k]][0] += nx; s_sim_nrm[at[k]][1] += ny; s_sim_nrm[at[k]][2] += nz; }
}
static void river_sim(void)
{
    const float s = 1.0f, damp = 0.995f, couple = 0.01f, pull = -0.00005f;   /* 0xE34878.. (0x1E68E0) */
    const float a = s * 0.8660254f, b = s * 0.5f, ny1 = b * a - a * s * -0.5f, ny2 = b * 0.0f - a * s;
    uint32_t o, nv, res, data;
    int n, i;
    if ((dbg() & DBG_NOSIM) || !sim_setup()) return;
    n = s_sim.n;
    if (s_sim_count % 5 == 0) {   /* 0x1E4950 */
        float x = (rndf() - 0.5f) * 30.0f - 35.0f, z = (rndf() - 0.5f) * 10.0f - 14.0f;
        int k = sim_lookup(x, z);
        if (k >= 0) s_sim_h[k] = -0.05f;
    }
    if (!fighter_shown(0) && !fighter_shown(1) && (rnd() & 0x7F) == 0)
        s_sim_h[(uint32_t)rnd() % (uint32_t)(n - 1) + 2] = -1.0f;   /* up to n: one spare node */
    for (i = 1; i < n; i++) {
        const uint16_t *q = s_sim_nbr[i];
        float sum = s_sim_h[q[0]] + s_sim_h[q[1]] + s_sim_h[q[2]] + s_sim_h[q[3]] + s_sim_h[q[4]] + s_sim_h[q[5]];
        s_sim_v[i] = s_sim_h[i] * pull + (sum - s_sim_h[i] * 6.0f) * couple + damp * s_sim_v[i];
    }
    for (i = 1; i < n; i++) {
        s_sim_h[i] += s_sim_v[i];
        s_sim_nrm[i][0] = 0.0f; s_sim_nrm[i][1] = 1.0f; s_sim_nrm[i][2] = 0.0f;
    }
    for (i = 1; i < n; i++) {
        const uint16_t *q = s_sim_nbr[i];
        float d5, d;
        if (!q[5]) continue;
        d5 = s_sim_h[q[5]] - s_sim_h[i];
        if (q[4]) {
            d = s_sim_h[q[4]] - s_sim_h[i];
            sim_tri(i, q[4], q[5], a * d - d5 * a, ny1, d5 * s * -0.5f - b * d);
        }
        if (q[3]) {
            d = s_sim_h[q[3]] - s_sim_h[i];
            sim_tri(i, q[5], q[3], d * a - d5 * 0.0f, ny2, d5 * s - d * b);
        }
    }
    /* 0x2784E0: into stream 0 of the water (0x20 a vertex, normal at +0xC) */
    o = obj(0xC4);
    if (!o) return;
    nv = MEM32(o + 0x10); res = MEM32(o + 0x14);
    if (!nv || nv > 0x10000u || !res) return;
    data = MEM32(res + 4) & 0x03FFFFFFu;
    if (!data) return;
    for (i = 1; i < n; i++) {
        uint32_t v = s_sim_voff[i];
        if (v % 0x20u || v / 0x20u >= nv) continue;
        memcpy((void *)XBOX_PTR(data + v + 0xC), s_sim_nrm[i], 12);
    }
}

static Mat s_world;   /* WorldMatrix: the falling petals are not raised */
static void draw_petals(void)
{
    int g, i;
    set_blend(0x302, 0x303);
    for (g = 0; g < 7; g++) {
        float a = s_group[g];
        if (a <= 0.0f) continue;
        for (i = s_pet_start[g]; i < s_pet_start[g + 1] && fx_room(); i++) {
            const Petal *q = &s_pet[i];
            s_w = s_world;
            w_translate(q->p[0], q->p[1], q->p[2]);
            w_rot_y(q->ry);
            w_rot_x(q->rx);
            draw_alpha(0x70, a);
        }
    }
}

/* Extra effect slot 1 (0x1E6F60), which 2U's FlushRenderQueue runs after
 * the fighters: the ground (Yozakura_DrawObject6D, 0x1E53C0) and, while
 * the river shows, its reflection and water (river_reflect), its surface
 * (0xAA, additive at half the river's blend: draw_river_surface) and the
 * floating petals (0x1E4BE0, object 0x71). The reflection runs after the
 * frame's lists, so the surface goes first in the effects list. */
static void draw_river_surface(void)
{
    if (!(s_river > 0.0f)) return;
    set_blend(0x302, 1);
    s_w = s_stage;
    draw_alpha(0xAA, s_river * 0.5f);
    set_blend(0x302, 0x303);
}
static void draw_ground(void)
{
    int i;
    set_blend(0x302, 0x303);
    s_w = s_stage;
    if (!(dbg() & DBG_PETALS)) draw_opaque(0x6D);
    if (s_river > 0.0f) {
        for (i = 0; i < 32; i++) if (s_float[i].life > 0) {
            s_w = s_stage;
            w_translate(s_float[i].p[0], s_float[i].p[1], s_float[i].p[2]);
            w_rot_y(s_float[i].ry);
            draw_opaque(0x71);
        }
    }
}

/* DOA3_YOZTEST_CAM="ex,ey,ez,tx,ty,tz" (testing, with DOA3_YOZAKURA_STORY):
 * the frame's view replaced by a LookAt from the eye to the target (world
 * space), e.g. down at the river, which the fight's camera seldom shows. */
static void test_camera(void)
{
    static int s_on = -1;
    static float e[3], t[3];
    float z[3], x[3], y[3], len, *m;
    int k;
    if (s_on < 0) {
        const char *v = getenv("DOA3_YOZTEST_CAM");
        s_on = v && yoz_test() && sscanf(v, "%f,%f,%f,%f,%f,%f", &e[0], &e[1], &e[2], &t[0], &t[1], &t[2]) == 6;
    }
    if (!s_on) return;
    for (k = 0; k < 3; k++) z[k] = t[k] - e[k];
    len = sqrtf(z[0] * z[0] + z[1] * z[1] + z[2] * z[2]);
    if (len < 1e-4f) return;
    for (k = 0; k < 3; k++) z[k] /= len;
    x[0] = -z[2]; x[1] = 0.0f; x[2] = z[0];   /* z x up, as DOA3's camera (0x29E30) */
    len = sqrtf(x[0] * x[0] + x[2] * x[2]);
    if (len < 1e-4f) return;
    x[0] /= len; x[2] /= len;
    y[0] = x[1] * z[2] - x[2] * z[1]; y[1] = x[2] * z[0] - x[0] * z[2]; y[2] = x[0] * z[1] - x[1] * z[0];   /* x x z */
    m = (float *)XBOX_PTR(A_VIEW);
    for (k = 0; k < 3; k++) { m[k * 4 + 0] = x[k]; m[k * 4 + 1] = y[k]; m[k * 4 + 2] = z[k]; m[k * 4 + 3] = 0.0f; }
    m[12] = -(x[0] * e[0] + x[1] * e[1] + x[2] * e[2]);
    m[13] = -(y[0] * e[0] + y[1] * e[1] + y[2] * e[2]);
    m[14] = -(z[0] * e[0] + z[1] * e[1] + z[2] * e[2]);
    m[15] = 1.0f;
    MEM32(A_EYE_X) = f2u(e[0]); MEM32(A_EYE_Y) = f2u(e[1]); MEM32(A_EYE_Z) = f2u(e[2]);
    MEM32(A_TGT_X) = f2u(t[0]); MEM32(A_TGT_Y) = f2u(t[1]); MEM32(A_TGT_Z) = f2u(t[2]);
    PUSH32(esp, A_VIEW); PUSH32(esp, 0); PUSH32(esp, 0); sub_001DC3F0();   /* SetTransform(VIEW, view) */
}

static void yoz_draw(uint32_t work)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), xpr = MEM32(A_SLOT_FILES + slot * 12u);
    static uint32_t s_last_xpr;
    static unsigned s_sim_frame;
    int live;
    (void)work;
    if (!xpr || !s_scratch) return;
    if (xpr != s_last_xpr) { s_last_xpr = xpr; state_reset(); petals_reset(); bones_reset(); gpetals_clear(); s_bl_state = -1; s_sim.dat = 0; }
    /* the stage's animation moves on once a live frame (2U: not while
     * StageAnimFrozen; here not in the pause, 0x5A27A0 == 1) */
    live = s_sim_frame != s_live_frames && MEM8(A_PAUSED) != 1;
    s_sim_frame = s_live_frames;
    s_objs = A_SLOT_OBJS + slot * 0xA00u;
    s_mat_next = 0;
    test_camera();
    camera_update();
    call_push_matrix();
    m_copy_from_guest(&s_world, A_WORLD_MATRIX);
    s_w = s_world;
    w_translate(0.0f, 1.0f, 0.0f);
    s_stage = s_w;
    update_groups();
    update_fades();
    update_props();
    if (live) {
        s_sim_count++;
        bones_record();
        wind_step();
        if (s_river_on && s_river > 0.0f) {
            floaters_step();
            scroll_uv(obj(0xAA), 0.002f, 0.0001f);
            river_sim();
        }
    }
    draw_scenery();
    if (live) {
        gpetals_kick();
        gpetals_step();
        petals_step();
    }
    blossoms_update(live);
    if (yoz_test()) {   /* testing: the kicked-up petals */
        static unsigned s_n;
        if (s_n++ % 300 == 0) {
            int i, air = 0, down = 0;
            float b[3];
            for (i = 0; i < 128; i++) { if (s_gp[i].life == 7) down++; else if (s_gp[i].life > 0) air++; }
            bone_pos(0, 1, b);
            fprintf(stderr, "[YOZAKURA] ground petals: %d in the air, %d down; P1 bone 1 at %.2f %.2f %.2f, ground %.2f, shown %d %d\n",
                    air, down, b[0], b[1], b[2], ground_height(b[0], b[2]), fighter_shown(0), fighter_shown(1));
            fflush(stderr);
        }
    }
    if (fx_begin()) {
        draw_river_surface();
        if (!(dbg() & DBG_GPETALS)) draw_gpetals();
        draw_blossoms();
        if (!(dbg() & DBG_FPETALS)) draw_petals();
        fx_end();
    } else draw_river_surface();
    draw_ground();
    call_pop_matrix();
    s_first = 0;
}

/* DrawCurrentStage (0xE8590, EAX the stage work): its prologue, Yozakura,
 * its epilogue (0xBD6D0, a tail jump in the original). */
int yoz_draw_current(void)
{
    uint32_t work = eax, sb = ebx, ss = esi, ebp0 = g_seh_ebp, slot;
    if (!yoz_current()) return 0;
    slot = MEM8(A_STAGE_BANK_INDEX);
    eax = work;
    PUSH32(esp, 0); sub_000E8500();
    edx = 0x302; ecx = 0x40344; PUSH32(esp, 0); sub_001DDEB0();       /* SRCBLEND */
    MEM32(0x1EB068) = 0x302;
    edx = 0x303; ecx = 0x40348; PUSH32(esp, 0); sub_001DDEB0();       /* DESTBLEND */
    MEM32(0x1EB06C) = 0x303;
    call_set_matrix(A_WORLD_MATRIX);
    PUSH32(esp, 0); sub_000BD5B0();
    /* g_adwStageDrawParams (0x2999F8) ends at 0x4D: Yozakura takes the pair
     * most stages have */
    MEM32(0x596AC4) = 0x1800; MEM32(0x5964A4) = 0x1E00;
    ecx = slot; edx = 0x1800; eax = 0x1E00;
    PUSH32(esp, 0); sub_0017B0B0();
    yoz_draw(work);
    s_yoz_drawn = 1;
    ebx = sb; esi = ss;
    g_seh_ebp = ebp0;
    sub_000BD6D0();   /* tail jump: returns to DrawCurrentStage's caller */
    return 1;
}

/* Once a frame, at its end (d3d4134_frame_done). With DOA3_YOZAKURA_STORY set (testing):
 * screenshots (one every 10 s anywhere, one every 2 s while Yozakura is
 * drawn) and, with DOA3_AUTOPAD=1 too, the autopilot that walks the menus
 * into a Story fight from the game's own state: START on the title and the
 * attract loop, the main menu's cursor put on Story (cursor 0x5A0CD7, item ->
 * mode table 0x5A25D4) then A, A through Story's screens; nothing once
 * Yozakura is drawn. After DOA3_YOZAKURA_SHOTS fight screenshots (12) the
 * game exits, so a test run ends by itself. */
#define A_GAME_MODE      0x5A2858u   /* CurrentGameMode: 0 attract, 1 menu, 2 Story */
#define A_MENU_CURSOR    0x5A0CD7u
#define A_MENU_MODES     0x5A25D4u
extern volatile unsigned short g_autopad_buttons;
extern volatile unsigned char g_autopad_analog;
/* DOA3_YOZTEST_MODE=7 (testing): the autopilot picks Sparring instead of
 * Story and stops at the Stage Select: LEFT until the cursor (0x9B7BAA, an
 * index of the carousel 0x9B76C4) is on Yozakura's row, then, once its 3D
 * scene has loaded behind the carousel, screenshots and exit. The screen
 * is told by a stage loading while the game is in its menus (mode 1): the
 * Stage Select loads the highlighted stage (HandleStageDataLoaded); the mode
 * setup 0xD65A0, which also sets the stage cursor, runs at the main menu. */
#define A_STAGE_CURSOR   0x9B7BAAu
static int s_sel_open;     /* frame the Stage Select opened, 0 = not yet */
static unsigned s_yoz_loaded_at;   /* frame Yozakura loaded there */
static int test_mode(void)
{
    static int s_m = -1;
    if (s_m < 0) { const char *v = getenv("DOA3_YOZTEST_MODE"); s_m = v && *v ? atoi(v) : 2; }
    return s_m;
}
static void stage_loaded_in_menu(uint32_t id)
{
    if (!yoz_test() || MEM8(A_GAME_MODE) != 1) return;
    if (!s_sel_open) {
        s_sel_open = (int)s_frames + 1;
        fprintf(stderr, "[YOZTEST] stage select open: stage 0x%02X loaded (frame %u)\n", id, s_frames);
        fflush(stderr);
    }
    if (id == D2S_STAGE_ID) s_yoz_loaded_at = s_frames;
}
static void stage_select_test(void)
{
    static unsigned s_t, s_shots_here, s_presses;
    uint32_t n = MEM8(A_STAGE_COUNT), cur = MEM8(A_STAGE_CURSOR), i, want = 0xFF;
    s_t++;
    for (i = 0; i < n && i < 32; i++) if (MEM8(A_STAGE_ORDER + i) == YOZ_STAGE_ROW) want = i;
    if (s_t < 90) return;                        /* the screen's opening */
    if (cur != want && s_presses < 40) {
        if (s_t % 30 < 6) { g_autopad_buttons = 0x0004; if (s_t % 30 == 0) s_presses++; }   /* LEFT */
        return;
    }
    if (!s_yoz_loaded_at || s_frames < s_yoz_loaded_at + 180) return;   /* its scene, then the carousel back */
    if (s_t % 60 == 0 && s_shots_here < 3) {
        fprintf(stderr, "[YOZTEST] stage select: cursor %u (Yozakura's %u), screenshot\n", cur, want);
        fflush(stderr);
        d3d8_screenshot_request();
        if (++s_shots_here == 3) {
            fprintf(stderr, "[YOZTEST] stage select screenshots taken; exiting\n");
            fflush(stderr);
            ExitProcess(0);
        }
    }
}
static void autopilot(int drawn)
{
    static unsigned s_t, s_last_mode = 0xFFu;
    unsigned mode = MEM8(A_GAME_MODE), i;
    int tap = (s_t++ % 30u) < 6u;   /* 6 frames held, 24 released */
    g_autopad_buttons = 0; g_autopad_analog = 0;
    if (mode != s_last_mode) {
        fprintf(stderr, "[YOZTEST] game mode %u -> %u (frame %u)\n", s_last_mode, mode, s_frames);
        fflush(stderr);
        s_last_mode = mode;
    }
    if (s_sel_open && test_mode() != 2) {
        stage_select_test(); return;
    }
    if (drawn || !tap) return;
    if (mode == 0) { g_autopad_buttons = 0x0010; return; }          /* START */
    if (mode == 1) {
        for (i = 0; i < 16; i++)
            if (MEM8(A_MENU_MODES + i) == (unsigned)test_mode()) {
                if (MEM8(A_MENU_CURSOR) != i) MEM8(A_MENU_CURSOR) = (uint8_t)i;
                break;
            }
        if (i < 16) g_autopad_analog = 1;                              /* A */
        return;
    }
    g_autopad_analog = 1;                                              /* A */
}
void yoz_frame(void)
{
    static int s_max = -1;
    static unsigned s_exit_at;
    int drawn = s_yoz_drawn;
    s_yoz_drawn = 0;
    s_live_frames++;
    if (!yoz_test()) return;
    if (s_max < 0) { const char *v = getenv("DOA3_YOZAKURA_SHOTS"); s_max = v && *v ? atoi(v) : 12; }
    s_frames++;
    /* DOA3_YOZTEST_STAGE (hex): the stage the Story fights are put on
     * (default Yozakura; 0: the Story's own, for a reference run). With
     * DOA3_YOZTEST_TRACE=n, the n-th fight frame is traced (mtrace_manual_*,
     * the game's own Debug > "Trace the next frame"). */
    {
        static int s_stage = -1, s_trace = -1;
        static unsigned s_fight;
        if (s_stage < 0) { const char *v = getenv("DOA3_YOZTEST_STAGE"); s_stage = v && *v ? (int)strtoul(v, NULL, 16) : (int)D2S_STAGE_ID; }
        if (s_trace < 0) { const char *v = getenv("DOA3_YOZTEST_TRACE"); s_trace = v && *v ? atoi(v) : 0; }
        if (MEM8(A_GAME_MODE) == 2) {   /* the Story fights' stages (StoryModeInit 0x76E50 builds them; 0xFF ends) */
            uint32_t k;
            if (s_stage)
                for (k = 0; k < STORY_FIGHTS && MEM8(A_STORY_STAGES + k) != 0xFFu; k++)
                    MEM8(A_STORY_STAGES + k) = (uint8_t)s_stage;
            if (drawn || (!s_stage && MEM8(A_STAGE_BANK + MEM8(A_STAGE_BANK_INDEX)) >= 0x32)) s_fight++;
            if (!s_stage && s_fight > 300) drawn = 1;   /* a reference run's screenshots */
            if (s_trace > 0 && s_fight == (unsigned)s_trace) {
                extern volatile LONG g_doa3_trace_request;
                InterlockedExchange(&g_doa3_trace_request, 1);
                fprintf(stderr, "[YOZTEST] frame trace requested (fight frame %u, stage 0x%02X)\n",
                        s_fight, MEM8(A_STAGE_BANK + MEM8(A_STAGE_BANK_INDEX)));
                fflush(stderr);
            }
        }
    }
    autopilot(drawn);
    if (drawn) {
        if ((int)s_yoz_shots < s_max && s_frames % 120 == 0) {
            d3d8_screenshot_request();
            if (++s_yoz_shots == (unsigned)s_max) s_exit_at = s_frames + 90;
        }
    } else if (s_shots < 40 && s_frames % 600 == 0) {
        d3d8_screenshot_request();
        s_shots++;
    }
    if (s_exit_at && s_frames >= s_exit_at) {
        fprintf(stderr, "[YOZTEST] %u fight screenshots taken; exiting\n", s_yoz_shots);
        fflush(stderr);
        ExitProcess(0);
    }
}
