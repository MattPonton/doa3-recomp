/* rollback.480: DOA2 Ultimate's stages in DOA3, the guest side's core.
 *
 * The stages' files come from the player's DOA2U datahdd.afs, converted to
 * DOA3's layouts in memory (doa2u_stage.c). This file names them in the T:
 * name table and points each stage's file table row at them, relocates the
 * per-stage tables DOA3 ends at stage 0x4D, and runs what every imported
 * stage shares: Stage Select, its ground for SetupFloorAndWalls, lights,
 * fog, fighter lights, DOA2U's stage SE scripts, footsteps, the low-wall
 * splat and the draw hook, which hands the frame to the stage's own file
 * (yozakura.c, kokuan.c: DOA2U's stage code ported onto DOA3's engine).
 * The overrides that call in here are in recomp_manual.c.
 * The method: docs/STAGE_IMPORT_GUIDE.md; the stages: docs/YOZAKURA_PORT.md,
 * docs/KOKUAN_PORT.md. Offline only. */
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
#include "audio/dsound_hle.h"   /* DS_I3DL2_*: the host's corrections for DOA3's effects image */
#include "../doa2u_xbe.h"
#include "../log_settings.h"   /* doa3_log_enabled: the crash context only with logging on */
#include "d2s.h"
#include "d2s_fx.h"   /* d2s_fx_stream_vb: d2s_screen_quad reads the object's positions */
#include "yozakura.h"
#include "kokuan.h"
#include "aquarium.h"
#include "biolab.h"
#include "buraizenin.h"
#include "cyclotron.h"
#include "dangerzone.h"
#include "downtown.h"
#include "island.h"
#include "miyama.h"
#include "rayhouse.h"
#include "shrine.h"
#include "safari.h"
#include "prairie.h"
#include "greatwall.h"
#include "suspbridge.h"
#include "crimson.h"
#include "demonschurch.h"
#include "dragonhill.h"
#include "whitestorm.h"
#include "opera.h"
#include "aerialgardens.h"

void d3d8_screenshot_request(void);
extern uint32_t g_tdata_names;
extern int xbox_path_title_redirect_on(void);
uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);
uint32_t xbox_HeapAlloc(uint32_t size, uint32_t alignment);        /* the low heap: GPU-visible */
uint32_t xbox_HeapReserveTop(uint32_t size, uint32_t alignment);  /* the low heap's top (64-80 MB): CPU, and the host NV2A (27 bits) */

#define f2u d2s_f2u
#define u2f d2s_u2f

/* ── guest addresses (DOA3.1, Ghidra names) ─────────────────────────────── */
#define A_STAGE_BANK_INDEX   D2S_VA(0xC59865u)   /* StageBankIndex: the slot being drawn */
#define A_STAGE_BANK         D2S_VA(0x59D084u)   /* StageBank[slot]: stage id */
#define A_LOADED_BY_SLOT     D2S_VA(0x299D48u)   /* g_awLoadedStageBySlot */
#define A_FILE_IDS_HIGH      D2S_VA(0x3027F8u)   /* g_awStageFileIDsHigh {tgx, xpr, dat}, ids >= 0x32 (rows 0x32-0x5D) */
#define FILE_IDS_LAST_DOA3   0x5Du       /* its last row; row 0x5E is partial and another table follows */
#define FILE_IDS_LAST        0x7Fu       /* the relocated table's last row (ids stay below 0x80: signed readers) */
#define FILE_IDS_DMY_ROW     0x4Eu       /* a dmy.bin placeholder row, the fill of the new rows */
/* rollback.488: g_awStageFileIDsHigh as the game reads it (LoadStageFiles
 * 0x86120 and 0x8613C, the preload 0x84227: gen hand edits), moved by
 * d2s_names_init to a copy with a row for every id up to FILE_IDS_LAST so
 * the imported stages past 0x5D have one */
uint32_t g_file_ids_high = 0x3027F8u;
#define A_SLOT_FILES         D2S_VA(0x5A0D70u)   /* per slot {xpr, dat, ?} buffers */
#define A_SLOT_DAT          (D2S_VA(0x5A0D70u) + 4u)   /* rollback.491: the slot's dat, {xpr, dat, ?} a slot (12 bytes), set at its load (0xC590DC, SetupFloorAndWalls' copy, is 0 or stale before a fight's floor setup: the Stage Select reel) */
#define A_WORLD              D2S_VA(0x5964B0u)   /* DOA3's world matrix (the identity) */
#define A_SLOT_OBJS          D2S_VA(0x596EA0u)   /* stage objects, 0xA00 bytes a slot */
#define A_SLOT_TEXS          D2S_VA(0x5C85C8u)   /* stage textures in the xpr's order (RegisterXprResources 0x86F90), 400 a slot: 2U's Ptrs2 0xEAAD20 */
#define A_STORY_STAGES       D2S_VA(0x5B1440u)   /* the running Story's stage a fight (StoryModeInit 0x76E50; read at 0x73375) */
#define STORY_FIGHTS         7u
#define A_MATRIX_SP          D2S_VA(0xA49264u)   /* the matrix stack pointer (64-byte entries) */
#define A_WORLD_MATRIX       D2S_VA(0x5964B0u)
#define A_PAUSED             D2S_VA(0x5A27A0u)   /* 1 in the pause */
#define A_GAME_MODE          D2S_VA(0x5A2858u)   /* CurrentGameMode: 0 attract, 1 menu, 2 Story, 3 Time Attack, 5 Survival, 9 Tag Battle */

/* The ground block SetupFloorAndWalls (0xDBA40) fills for the floor code. */
#define G_MIN_X   D2S_VA(0x9B80E0u)
#define G_MAX_X   D2S_VA(0x9B80E4u)
#define G_CELL    D2S_VA(0x9B80E8u)
#define G_REF_Y   D2S_VA(0x9B80ECu)
#define G_BASE    D2S_VA(0x9B80F0u)
#define G_COUNT_X D2S_VA(0x9B80F4u)
#define G_VERTS   D2S_VA(0x9B80F8u)
#define G_MIN_Z   D2S_VA(0x9B80FCu)
#define G_COUNT_Z D2S_VA(0x9B8100u)
#define G_DEFS    D2S_VA(0x9B8104u)
#define G_MAX_Z   D2S_VA(0x9B8108u)
#define G_WALLS   D2S_VA(0x9B810Cu)
#define G_GRID    D2S_VA(0x9B8110u)

uint32_t g_stage_rows = 0x29C960u;   /* g_abStageSelectTable: 16-byte rows */
#define A_STAGE_ORDER        D2S_VA(0x9B76C4u)   /* g_abStageSelectOrder: the carousel's rows */
#define A_STAGE_COUNT        D2S_VA(0x29CA5Au)   /* its length, Random included */
#define ROW_RANDOM           0x0Eu
#define A_STAGE_CURSOR       D2S_VA(0x9B7BAAu)   /* StageListIndex (the select state's +0x1EA) */
#define A_STAGE_CAROUSEL     D2S_VA(0x9B78B0u)   /* its scroll state (0xD8060) */
#define ROWS_DOA3            0x0Fu       /* DOA3's rows: 0..0x0E */
#define ROW_TEMPLATE         0x01u       /* Forest (0x3A): name, preview, map place, flags */

/* g_awMenuSpriteRects (0x3049B8): 0x615 sprites of 12 bytes {u16 x0, y0, x1,
 * y1, texture slot}; a slot is 8 bytes {texture, palette} at 0x5A75A0 +
 * slot * 8 (g_apMenuSpriteTextures, 405 of them). The generated code reads
 * the table through g_sprite_rects; moved with two more sprites a stage,
 * its name (0x615 + 2s) and preview (0x616 + 2s), whose "slots" are 8 bytes
 * of our own: the slot field is only ever turned into 0x5A75A0 + slot * 8. */
uint32_t g_sprite_rects = 0x3049B8u;
uint32_t g_stage_cams = 0x3EC910u;   /* g_aStageSelectCameraLists ({u16 ids, count} a stage from 0x32) */
uint32_t g_stage_rooms = 0x299AD8u;  /* {room, slow-motion room} by stage bank */
uint32_t g_i3dl2_rooms = 0x2D3EB8u;  /* I3DL2 presets, 0x30 bytes each */
uint32_t g_stage_envs = 0x303B48u;   /* g_aiStageSoundBankFiles: int a stage */
uint32_t g_stage_env_last = 0x4Du;
extern uint32_t g_tag_jumpins;
extern uint32_t g_tdata_pairs, g_tdata_tmp;
void d2s_init_region_defaults(void)
{
    if (!DOA3_IS_PAL()) return;
    g_file_ids_high = 0x3031F8u;
    g_stage_rows    = 0x29D370u;
    g_sprite_rects  = 0x3053B8u;
    g_stage_cams    = 0x3ED368u;
    g_stage_rooms   = 0x29A4E8u;
    g_i3dl2_rooms   = 0x2D48B8u;
    g_stage_envs    = 0x304548u;
    g_tag_jumpins   = 0x2202E0u;
    g_tier_partner  = 0x300218u;
    g_trans_defs    = 0x220598u;
    g_tdata_names   = 0x5B2B90u;
    g_tdata_pairs   = 0x5B28A8u;
    g_tdata_tmp     = 0x5B3B98u;
}
#define STAGE_ENVS_N         0x100u      /* the copy: every byte index the generated code may use */
#define ENV_FILE_BASE        0x406u
#define A_AUDIO_BUFS         D2S_VA(0x2D3E80u)   /* the audio queue's buffers; slots 4 and 5 the stage SE banks */
#define SPRITES              (DOA3_IS_PAL() ? 0x616u : 0x615u)
#define A_SPRITE_SLOTS       D2S_VA(0x5A75A0u)

/* ── the stages, guest side ────────────────────────────────────────────────
 * Per stage: its Stage Select row (after DOA3's 15), its sound bank's value
 * in g_aiStageSoundBankFiles (an unused dmy.bin of loadfile.afs, which
 * d2s_load_file turns into the stage's bank: no stage's row names it), the
 * stage SE record DOA2U triggers on a wall splat (-1 none), its per-area
 * reverb rooms (DOA2U's table of D2S_AREA_ROOMS room ids by SubStageID, 0
 * none), its slow-motion room by area when DOA2U's GetStageSlowMotionReverbRoom
 * (0x14A140) picks one by SubStageID instead of the row's, and its own
 * file's entry points. */
typedef struct {
    uint8_t row;
    uint32_t env;                     /* loadfile.afs entry - 0x406 */
    int splat_rec;
    uint32_t area_rooms;              /* DOA2.xbe: u32 room by area (Koku An 0x74F060), 0 none */
    uint16_t area_slow[2];            /* DOA2U room ids by area, from 0x14A140's code (Koku An: 0x7A - (SubStageID != 1)); 0: the row's */
    int  (*boot)(void);               /* at d2s_names_init: its tables and allocations; 0 = off */
    void (*draw)(int live);           /* DrawCurrentStage's body */
    int  (*surface)(float x, float z);   /* DOA2U's footstep surface */
    const uint32_t *(*fog)(void);     /* the stage's fog now (8 dwords), NULL: its table's */
    const D2SProps *props;            /* its props, NULL none */
    /* the fighters' lights now (DOA2U's 4 descs, 22 dwords each; win 1 for
     * the win pose's), NULL: its rows of DOA2U's fighter light tables */
    const uint32_t *(*fighter_lights)(int win);
    /* DOA2U's late extra effects (particles, sprites): after the frame's
     * render list 0xAD8A78, so after the fighters; NULL none */
    void (*late)(void);
    /* rollback.486, the shared-core pass (STAGE_IMPORT_GUIDE.md 22): */
    uint8_t lists;                    /* D2S_LIST_*: the Stage Select lists, DOA2U's spans (0: singles) */
    /* the splat SE record for fighter f's splat (DOA3's +0x40 turning 1),
     * -1 none; NULL: splat_rec. For a stage with several (Aquarium). */
    int  (*splat_pick)(int f);
    /* DOA2U's stage event (FUN_0014A380 from 0x107B60) on DOA3's state edges:
     * kind D2S_EV_*, wall2u DOA2U's type of the wall nearest the fighter
     * (within 1.5; -1 none). Fight frames only (not replays, reels, pause). */
    void (*event)(int f, int kind, int wall2u);
    /* DOA2U's head-hit hook (0x14A490 from UpdateHitStates 0x116030): 1 when
     * the stage took the hit (Island's prop, Crimson lower); d2s_head_hit */
    int  (*head_hit)(int f);
    /* the stage's own state in the replay: D2S_REPLAY_BYTES a frame, saved
     * with each recorded frame (play 0) and given back with each played one
     * (play 1); d2s_replay_save / _load */
    void (*replay)(uint8_t *bytes, int play);
    /* SampleHeight (0xDBE20) for the stage: 1 with *y set, 0 DOA3's */
    int  (*height)(float x, float z, float *y);
} GuestStage;
/* The rows: DOA3 select row 0x0F + index, its own unused dmy.bin bank
 * (loadfile.afs entry - 0x406; FindQueuedAudioBank 0x86A20 compares the
 * low byte, so every stage has its own), DOA2U's splat record. The nine
 * of rollback.486 take dmy.bin values 31-39 (0x425-0x42D): see
 * STAGE_IMPORT_GUIDE.md 3.2 for the check. */
static const GuestStage k_g[D2S_COUNT] = {
    { 0x0F, 27 /* 0x421 */, 0xF8, 0, { 0, 0 }, yoz_boot, yoz_draw, yoz_surface, NULL, &yoz_props, NULL, NULL, 0, NULL, NULL, NULL, yoz_replay },
    { 0x10, 30 /* 0x424 */, -1, 0x74F060u, { 121, 122 }, nk_boot, nk_draw, nk_surface, nk_fog, &nk_props, nk_fighter_lights, NULL, 0, NULL, NULL, NULL, nk_replay },   /* its effects: extra effects 0 / 3 (d2s_extra_effect) */
    { 0x11, 31, -1, 0, { 0, 0 }, aq_boot,  aq_draw,  aq_surface,  NULL, NULL, NULL, NULL, D2S_LIST_TAG, aq_splat_pick, NULL, NULL, aq_replay },
    { 0x12, 48 /* rollback.490: 32 is DOA3 0x41's */, -1, 0, { 0, 0 }, bl_boot,  bl_draw,  bl_surface,  bl_fog, NULL, NULL, NULL, D2S_LIST_SINGLES, NULL, bl_event, NULL, bl_replay },
    { 0x13, 33, -1, 0, { 0, 0 }, bz_boot,  bz_draw,  bz_surface,  NULL, NULL, bz_fighter_lights, bz_late, D2S_LIST_SINGLES },
    { 0x14, 34, -1, 0, { 0, 0 }, cy_boot,  cy_draw,  cy_surface,  NULL, NULL, NULL, cy_late, D2S_LIST_BOTH, NULL, NULL, NULL, cy_replay },
    { 0x15, 50 /* rollback.490: 35 is DOA3 0x44's */, -1, 0, { 0, 0 }, dz_boot,  dz_draw,  dz_surface,  dz_fog, NULL, dz_fighter_lights, NULL, D2S_LIST_BOTH, NULL, NULL, NULL, dz_replay },
    { 0x16, 36, -1, 0, { 0, 0 }, dt_boot,  dt_draw,  dt_surface,  NULL, NULL, NULL, NULL, D2S_LIST_BOTH, NULL, dt_event, NULL, dt_replay, dt_height },
    { 0x17, 59 /* rollback.490: 37 is DOA3 0x46's */, -1, 0, { 0, 0 }, isl_boot, isl_draw, isl_surface, NULL, &isl_props, NULL, isl_late, D2S_LIST_SINGLES, NULL, NULL, isl_head_hit, isl_replay },
    { 0x18, 38, -1, 0, { 0, 0 }, mi_boot,  mi_draw,  mi_surface,  mi_fog, NULL, NULL, mi_late, D2S_LIST_BOTH, NULL, mi_event, NULL, mi_replay, NULL },
    { 0x19, 60 /* rollback.490: 39 is DOA3 0x48's */, -1, 0, { 0, 0 }, rh_boot,  rh_draw,  rh_surface,  rh_fog, NULL, rh_fighter_lights, rh_late, D2S_LIST_BOTH, NULL, rh_event, NULL, rh_replay, NULL },
    /* the remaining stages (skeletons; each stage agent owns its rows) */
    { 0x1A, 61 /* rollback.490: 40 is DOA3 0x49's */, -1, 0, { 0, 0 }, shr_boot, shr_draw, shr_surface, NULL, NULL, NULL, shr_late, D2S_LIST_SINGLES, NULL, NULL, NULL, shr_replay, shr_height },
    { 0x1B, 41, -1, 0, { 0, 0 }, sf_boot, sf_draw, sf_surface, NULL, &sf_props, NULL, sf_late, D2S_LIST_SINGLES, NULL, sf_event, NULL, sf_replay },
    { 0x1C, 42, -1, 0, { 0, 0 }, pr_boot, pr_draw, pr_surface, NULL, NULL, NULL, NULL, D2S_LIST_SINGLES },
    { 0x1D, 43, -1, 0, { 0, 0 }, gw_boot, gw_draw, gw_surface, NULL, NULL, NULL, gw_late, D2S_LIST_SINGLES, NULL, gw_event, NULL, gw_replay },
    { 0x1E, 44, -1, 0, { 0, 0 }, sb_boot, sb_draw, sb_surface, NULL, &sb_props, sb_fighter_lights, sb_late, D2S_LIST_SINGLES, NULL, sb_event, NULL, sb_replay, sb_height },
    { 0x1F, 45, -1, 0, { 0, 0 }, cr_boot, cr_draw, cr_surface, NULL, NULL, NULL, NULL, D2S_LIST_SINGLES },
    { 0x20, 46, -1, 0, { 0, 0 }, cr2_boot, cr2_draw, cr2_surface, NULL, NULL, NULL, NULL, D2S_LIST_NONE },
    { 0x21, 47, -1, 0, { 0, 0 }, dc_boot, dc_draw, dc_surface, NULL, NULL, NULL, dc_late, D2S_LIST_SINGLES, NULL, dc_event, NULL, dc_replay },
    { 0x22, 0xFFFFFFFFu /* the upper's bank (as DOA3's lower tiers, 0x303B48) */, -1, 0, { 0, 0 }, dc2_boot, dc2_draw, dc2_surface, NULL, &dc2_props, dc2_fighter_lights, NULL, D2S_LIST_NONE, NULL, dc2_event, NULL, dc2_replay },
    { 0x23, 49, -1, 0, { 0, 0 }, dh_boot, dh_draw, dh_surface, NULL, NULL, NULL, dh_late, D2S_LIST_SINGLES, NULL, dh_event, NULL, dh_replay },
    { 0x24, 0xFFFFFFFFu /* DOA3's lower tiers have none: the upper's env_PO bank serves both */, -1, 0, { 0, 0 }, dh2_boot, dh2_draw, dh2_surface, NULL, NULL, NULL, dh2_late, D2S_LIST_NONE, NULL, dh2_event, NULL, dh2_replay },
    { 0x25, 51, -1, 0, { 0, 0 }, ws_boot, ws_draw, ws_surface, NULL, NULL, NULL, NULL, D2S_LIST_SINGLES },
    { 0x26, 52, -1, 0, { 0, 0 }, ws2_boot, ws2_draw, ws2_surface, NULL, NULL, NULL, NULL, D2S_LIST_NONE },
    { 0x27, 53, -1, 0, { 0, 0 }, op_boot, op_draw, op_surface, op_fog, NULL, op_fighter_lights, op_late, D2S_LIST_SINGLES, NULL, op_event, NULL, op_replay },
    { 0x28, 54, -1, 0, { 0, 0 }, op2_boot, op2_draw, op2_surface, NULL, NULL, NULL, op2_late, D2S_LIST_SINGLES, NULL, op2_event, NULL, op2_replay },   /* rollback.489: listed (no other-id variants yet) */
    { 0x29, 55, 0x75 /* 0x14F2F0: the splat flag 0xDF3A78 */, 0, { 0, 0 }, ag_boot, ag_draw, ag_surface, NULL, &ag_props, ag_fighter_lights, NULL, D2S_LIST_SINGLES, NULL, ag_event, NULL, ag_replay },
    { 0x2A, 56, -1, 0, { 0, 0 }, ag2_boot, ag2_draw, ag2_surface, NULL, NULL, NULL, NULL, D2S_LIST_NONE, NULL, ag2_event, NULL, ag2_replay },
    { 0x2B, 57, 0x75 /* 0x1569A0, as the day's */, 0, { 0, 0 }, agn_boot, agn_draw, agn_surface, NULL, NULL, NULL, NULL, D2S_LIST_SINGLES },   /* rollback.489: listed (no other-id variants yet) */
    { 0x2C, 58, -1, 0, { 0, 0 }, agn2_boot, agn2_draw, agn2_surface, NULL, NULL, NULL, NULL, D2S_LIST_NONE },
};
static int s_ok[D2S_COUNT];       /* names set and the file table row points at them */
static uint32_t s_se_name[D2S_COUNT];   /* the sound bank's T: name index, 0 none */
static int s_area[D2S_COUNT];     /* the current area (DOA2U SubStageID) */
static int s_reset[D2S_COUNT];    /* StageWorkReset since the stage last asked */
static D2SStageTables s_tab[D2S_COUNT];
static int s_test = -1;
static unsigned s_frames, s_shots, s_stage_shots;
unsigned d2s_live_frames;

/* ── crash context (2026-12-10) ────────────────────────────────────────────
 * Which imported stage's code the game thread is running, and in which of
 * its entry points: set around every call into a stage (and the core's
 * per-frame work for it), put back after, so nested calls report the
 * innermost. main.c's crash, hang and guard handlers print it
 * (d2s_crash_context), and a bad guest access skipped while it is set is
 * logged (d2s_crash_skip) instead of passing without a word. */
static volatile int s_crumb_stage = -1;
static const char *volatile s_crumb_where;
static volatile int s_crumb_loaded = -1;      /* the last imported stage loaded */
static volatile unsigned s_crumb_loaded_slot;
static volatile unsigned s_crumb_skips;       /* bad accesses skipped in stage code */
typedef struct { int s; const char *w; } D2SCrumb;
static D2SCrumb crumb(int s, const char *w)
{
    D2SCrumb o;
    o.s = s_crumb_stage; o.w = s_crumb_where;
    s_crumb_where = w; s_crumb_stage = s;
    return o;
}
static void crumb_back(D2SCrumb o) { s_crumb_where = o.w; s_crumb_stage = o.s; }
int d2s_drawn;
uint32_t d2s_scratch;              /* guest scratch: matrices handed to the draw code */
#define SCRATCH_SIZE 0x1000u
static int s_se_reset;             /* the stage sounds restart on the next live frame (se_frame) */
static int se_tables_load(int s);

const D2SStageTables *d2s_tables(int s) { return s >= 0 && s < D2S_COUNT ? &s_tab[s] : NULL; }
int d2s_ready(int s) { return s >= 0 && s < D2S_COUNT && s_ok[s]; }
int d2s_area(int s) { return s >= 0 && s < D2S_COUNT ? s_area[s] : 0; }
/* DOA3's tier bytes (its multi-area stages: SetupFloorAndWalls 0xDBA40 by
 * them, 0xDBCC0 the next): 0xC59863 the area, 0xC59864 the one before,
 * 0xC59862 set once a transition has run this round (DOA3 then gives no
 * more over-the-wall falls). Zeroed at a fight's start (0x76DD0). A stage
 * whose areas follow them (Koku An) reads its area there at each
 * SetupFloorAndWalls, so rounds after a fall stay in the new area, as
 * DOA2U's and DOA3's own do. */
#define A_TIER       D2S_VA(0xC59863u)
#define A_TIER_PREV  D2S_VA(0xC59864u)
#define A_TIER_DONE  D2S_VA(0xC59862u)
static int s_test_area[D2S_COUNT];
int d2s_test_area(int s) { return s >= 0 && s < D2S_COUNT ? s_test_area[s] : 0; }
static int area_follows_tier(int s) { return s == D2S_KOKUAN; }
int d2s_tier_of_area(int s, int a);   /* d2s_tiers.c: DOA3's tier byte (0 / 1) for the area */
void d2s_tiers_set_area(int s, int a); /* d2s_tiers.c: the area set (the previous one kept) */
static int s_in_set_area;
void d2s_set_area(int s, int a)
{
    int reset, se = s_se_reset;
    if (s < 0 || s >= D2S_COUNT || a < 0 || a >= D2S_AREAS || doa2u_stage_area_section(s, a) < 0) return;
    reset = s_reset[s];
    MEM8(A_TIER_PREV) = MEM8(A_TIER);
    /* rollback.487: DOA3's tier byte stays 0 / 1 (its rows are indexed by
     * it); Koku An's areas are 0 / 1 anyway */
    MEM8(A_TIER) = (uint8_t)(area_follows_tier(s) ? a : d2s_tier_of_area(s, a));
    MEM8(A_TIER_DONE) = 1;
    d2s_tiers_set_area(s, a);
    s_area[s] = a;
    s_in_set_area = 1;
    PUSH32(esp, 0); sub_000DBA40();   /* SetupFloorAndWalls: d2s_after_floor puts the area's ground in */
    s_in_set_area = 0;
    s_reset[s] = reset;               /* an area change is not a round: no Init, no SE reset */
    s_se_reset = se;
}
/* rollback.490: a stage's files were (re)loaded into a slot since its draw
 * last asked. The slots' xpr buffers sit at fixed addresses (0x5A0D70 /
 * 0x5A0D7C: one 0xE00000 block), so a stage loaded again into the slot it
 * had (the next fight, or after another stage) has the same xpr address:
 * the stages' "xpr != s_last_xpr" test alone missed it and kept the last
 * load's host state over the fresh file. Bit per slot. */
static uint8_t s_load_new[D2S_COUNT];
/* rollback.491: loads into each slot so far (any stage's): host state tied
 * to one slot's files (a shared module's, d2s_deform.c) is stale once it
 * moves on */
static unsigned s_slot_epoch[2];
unsigned d2s_slot_epoch(unsigned slot) { return s_slot_epoch[slot & 1u]; }
int d2s_take_load(int s)
{
    uint32_t bit;
    if (s < 0 || s >= D2S_COUNT) return 0;
    bit = 1u << (MEM8(A_STAGE_BANK_INDEX) & 1u);
    if (!(s_load_new[s] & bit)) return 0;
    s_load_new[s] &= (uint8_t)~bit;
    return 1;
}
/* rollback.491: a fight's first round began (its floor setup, no round won
 * on either side). DOA2U loads a stage for each fight, so its "a load"
 * state (Danger Zone's first-round clock, Yozakura's fallen petals) is a
 * fight's; DOA3 fights on the copy the Stage Select's reel loaded, and a
 * rematch on the last fight's, without a load. One-shot, as d2s_take_reset;
 * a stage takes it with (before) its reset. */
#define P_WINS 0x60u   /* Player record: rounds won (0x59CFB8 / 0x59D020) */
static uint8_t s_fight_new[D2S_COUNT];
int d2s_take_fight_start(int s)
{
    int r;
    if (s < 0 || s >= D2S_COUNT) return 0;
    r = s_fight_new[s];
    s_fight_new[s] = 0;
    return r;
}
int d2s_take_reset(int s)
{
    int r;
    if (s < 0 || s >= D2S_COUNT) return 0;
    r = s_reset[s];
    s_reset[s] = 0;
    return r;
}
/* rollback.495: DOA3's StageWorkReset 0xE8290 (the stage task 0xE8030 when
 * the stage or slot changed or 0x599878 asks: the Stage Select's preview
 * switch 0xD3590 and its camera move 0xD3240 set it). With a fight's scene
 * (0x598E80 != 0) it runs SetupFloorAndWalls, and d2s_after_floor does the
 * round's resets; in the menus it runs only its per-stage init switch, by
 * id 0x33-0x4D, so DOA3's own stages restart at every preview switch even
 * when the reel shows a copy already in its slot, and the imported ones
 * (no case) carried on from wherever they last were: a reel stage that was
 * not loaded again kept its last script, effects and sounds, and whatever
 * the other slot's stage left in the shared modules. DOA2U's scroll
 * (StageScrollTask 0x69E80) sets 0x87AD3A for each stage it shows, so its
 * StageUpdateTask 0x14C610 runs StageWorkReset 0x14C4A0: InitStageCollisionData
 * (SubStageID from the scroll's table), ResetStageWind, the light
 * (0x14C430), the ambient sound scripts and the stage's Init. Here the same
 * for an imported stage outside a fight: the area back to the start one,
 * the SE records, shake and rumble reset, and the Init (d2s_take_reset).
 * The scroll also loads each stage it shows (ForceStageLoad), so each shows
 * from a load's state: the state a fight's start gives back
 * (d2s_take_fight_start: Yozakura's fallen petals, Danger Zone's clock,
 * Cyclotron's lightning) is given back here too.
 * Called after DOA3's own body (recomp_manual.c). */
static void s_reset_frame_globals(void)
{
    void d2s_fx_shake_reset(void);
    void d2s_fx_rumble_reset(void);
    d2s_fx_shake_reset();
    d2s_fx_rumble_reset();
}
static unsigned doa2u_id(int s);
static int s_fog_ovr_stage = -1;
void d2s_stage_work_reset(void)
{
    int s = d2s_current();
    void d2s_tiers_cancel(void);
    s_fog_ovr_stage = -1;
    if (MEM8(D2S_VA(0x598E80u)) == 0) d2s_tiers_cancel();   /* a fight quit in mid-transition */
    if (s < 0) { d2s_fx_water_disown(); return; }
    if (MEM8(D2S_VA(0x598E80u)) != 0) return;
    s_area[s] = s_test_area[s];
    s_se_reset = 1;
    s_reset[s] = 1;
    s_fight_new[s] = 1;
    s_reset_frame_globals();
    d2s_fx_wind_reset(doa2u_id(s));
    d2s_shadow_scale(-1, 1.0f);
    if (d2s_test()) {
        fprintf(stderr, "[D2S] stage work reset outside a fight: stage %d (DOA3 0x%02X, slot %u), Init on its next draw\n",
                s, MEM8(A_STAGE_BANK + MEM8(A_STAGE_BANK_INDEX)), MEM8(A_STAGE_BANK_INDEX));
        fflush(stderr);
    }
}

/* ── the stage props (DOA3's per-stage switches, recomp_manual.c) ─────── */
static const D2SProps *props_now(void)
{
    int s = d2s_current();
    const D2SProps *p = s >= 0 ? k_g[s].props : NULL;
    return p && p->count() >= 0 ? p : NULL;
}
int d2s_props_on(void) { return props_now() != NULL; }
int d2s_prop_count(void)
{
    const D2SProps *p;
    int r;
    D2SCrumb c = crumb(d2s_current(), "props: count");
    p = props_now();
    r = p ? p->count() : -1;
    crumb_back(c);
    return r;
}
int d2s_prop_collider(unsigned i, uint32_t out)
{
    const D2SProps *p = props_now();
    if (!p) return 0;
    MEM32(out + 0x20) = 0;
    MEM32(out + 0x24) = 0;
    {   D2SCrumb c = crumb(d2s_current(), "props: collider");
        eax = (uint32_t)(i < (unsigned)p->count() && p->collider(i, out));
        crumb_back(c); }
    return 1;
}
uint32_t d2s_prop_yaw(unsigned i)
{
    const D2SProps *p = props_now();
    return p && p->yaw && i < (unsigned)p->count() ? p->yaw(i) & 0xFFFFu : 0u;
}
int d2s_prop_disabled(unsigned i, uint32_t *r)
{
    const D2SProps *p = props_now();
    if (!p) return 0;
    {   D2SCrumb c = crumb(d2s_current(), "props: disabled");
        *r = (uint32_t)(p->disabled && i < (unsigned)p->count() && p->disabled(i));
        crumb_back(c); }
    return 1;
}
int d2s_prop_impact(unsigned i, unsigned fighter)
{
    const D2SProps *p = props_now();
    if (!p) return 0;
    /* rollback.495: impact NULL is DOA2U's ReturnZero (Aerial Gardens' 0x6E50F0): nothing */
    if (p->impact && i < (unsigned)p->count()) {
        D2SCrumb c = crumb(d2s_current(), "props: impact");
        p->impact(i, fighter);
        crumb_back(c);
    }
    return 1;
}
/* StartWallSplatReactions 0xA7990 (gen hand edits at 0xA79C4 / 0xA7BE2, EBX
 * the fighter in splat state 1 / 4): a hit on one of the stage's props
 * named in D2SProps.hit_react (the prop index 0x9B2458, -1 for a wall)
 * goes to the case DOA3 gives Lost World's (also Ice Cave's, Azuchi
 * outside's) props instead of the default's: thrown into it (0xA79EE),
 * NotifyStagePropImpact and, for a wall throw (0x9B2898 = 2), row 11
 * (0x2D3CA0); hit into it (0xA7DF0: wall type 0x5CC720 = 0x18, an impact
 * pending, within 3), row 10 (0x2D3C98, DOA2U's prop row). The default
 * gives a wall's splat, close splat or low-wall bend. */
#define A_HIT_PROP D2S_VA(0x9B2458u)   /* int a fighter: the prop its wall hit is on, -1 none */
int d2s_prop_reaction(uint32_t f)
{
    static unsigned s_logged;
    const D2SProps *p = props_now();
    int32_t i;
    if (f > 1 || !p || !p->hit_react) return 0;
    i = (int32_t)MEM32(A_HIT_PROP + f * 4u);
    if (i < 0 || i >= p->count() || i > 31 || !(p->hit_react >> i & 1u)) return 0;
    if (d2s_test() && s_logged++ < 12) {
        fprintf(stderr, "[%s] prop %d hit: P%u, Lost World's prop reaction\n", doa2u_stage_info(d2s_current())->tag, (int)i, f + 1);
        fflush(stderr);
    }
    return 1;
}
/* DOA2U's CheckSecondaryFallOverStage (0x101C00, stage and SubStageID):
 * stages 3, 0xD, 0x1F, 0x30 (Yozakura), 0x31 and Koku An's (0x13) area 1.
 * Its users, StartWallSplatReactions 0x107550 (a thrown or held fighter
 * against a wall: the prop impact and no splat), ProcessWallSplatAndSlamEffects
 * 0x107B60 (thrown in the over-the-wall state: state 1), 0x106A70 and the
 * wall-throw splat test 0x106050, are DOA3's 0xA7990, 0xA8B10, 0xABA50 and
 * 0xABB40, where the group is DOA3's 0x37 / 0x40 / 0x43 / 0x4C (Ice Cave,
 * Lost World, Azuchi outside, an Aqua Palace): gen hand edits (and the 0xABB40
 * override) put the current imported stage in it when this says so. */
int d2s_secondary(void)
{
    int s = d2s_current();
    uint32_t id;
    if (s < 0) return 0;
    id = doa2u_stage_info(s)->doa2u_id;
    switch (id) {
    case 0x03: case 0x0D: case 0x1F: case 0x30: case 0x31: return 1;
    case 0x13: return d2s_area(s) == 1;
    default: return 0;
    }
}
static uint32_t doa3_id(int s);
static uint32_t doa2u_id(int s);
/* DOA2U's danger-wall group FUN_00101B10 (stage, SubStageID): 2, 9, 0xD,
 * 0x14, 0x18, 0x1F, 0x21, 0x25, 0x29, 0x2A, 0x31, 0x33, 0x38; 5 in
 * SubStageID 1. ProcessWallSplatAndSlamEffects 0x107B60 keeps a fighter's
 * GroundSlamType 2 (a slam into a wall: the danger wall's explosion and
 * damage) on these stages. DOA3's 0xA8B10 keeps it on its own danger
 * stages (its switch on id - 0x35: the case at 0xA8B67, a prop near or a
 * 0xC / 0xD / 0x18 wall near, 0xAA440); a gen hand edit there (rollback.486)
 * sends the current imported stage to that case when this says so. */
int d2s_danger_stage(void)
{
    int s = d2s_current();
    return s >= 0 && doa2u_danger_group(doa2u_id(s), d2s_area(s));   /* the list: doa2u_stage.c */
}
/* 2026-12-20: DOA2U's FUN_00105030 (0x107B60's keep test for GroundSlamType
 * 2 on the danger group): the wall nearest the fighter, at any distance
 * (FindNearestWallForFighter), is a fall-over type (0x14 / 0x15 / 0x26).
 * The user (2026-12-20: Ray House's wall slams had lost their sound): the
 * nearest wall is DOA2U's query type 3, which leaves out every wall of type
 * 0xE or less and the 0xFE outer walls (doa2u_stage_wall_nearest2u); taking
 * any wall let an outer or plain wall beside the ring win, and the slam
 * was dropped.
 * The core's D2S_EV_SLAM_WALL comes from a latch set before DOA3's 0xA8B10
 * decides (rollback.488), so it is every slam into any wall: a stage whose
 * DOA2U code reads the kept 2 asks this. */
int d2s_slam_wall_kept2u(int f)
{
    int s = d2s_current();
    uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
    int w;
    if (s < 0 || f < 0 || f > 1) return 0;
    w = doa2u_stage_wall_nearest2u(s, d2s_area(s), MEMF(p + 4u), MEMF(p + 0xCu));
    if (d2s_test()) {
        fprintf(stderr, "[D2S] slam into a wall f%d at (%.2f %.2f): DOA2U nearest wall %02X: %s\n", f, MEMF(p + 4u), MEMF(p + 0xCu),
                w & 0xFF, doa2u_fallover_wall(w) ? "kept" : "dropped");
        fflush(stderr);
    }
    return doa2u_fallover_wall(w);
}
/* the same for the stage id 0xABAE0 is asked about (AL) */
/* DOA2U's danger-KO flag 0x87D22C = 2 is DOA3's 0x5A25DC = 2: cleared at
 * each stage frame's start (ResetStageFrameFlags 0xE8180, DOA2U 0x14C280),
 * set by X-Octagon's electrified walls (0x144660) and Danger Zone
 * (0x10E580); a KO while it is up gets DOA3's danger KO (0x6BDD0, the KO
 * text 0x566E0). Stage code calls it where DOA2U's sets 0x87D22C. */
void d2s_danger_ko(void) { MEM8(D2S_VA(0x5A25DCu)) = 2; }
int d2s_danger_stage_id(uint32_t doa3_stage)
{
    int s = d2s_current();
    return s >= 0 && doa3_stage == doa3_id(s) && d2s_danger_stage();
}
/* DOA2U's IsStageFallOverWallAllowed 0x101B80 (stage, SubStageID): 1, 8,
 * 0xC, 0xF, 0x10, 0x15, 0x1A, 0x22, 0x23, 0x28, 0x29; Koku An 0x13 and
 * Suspension Bridge 0x39 in SubStageID 0. DOA3's counterpart is 0xABAE0 (AL
 * the stage id; its override approves the current imported stage when this
 * says so). Koku An's own case stays kokuan.c's (nk_fall_allowed: its band
 * and walkway rules). */
int d2s_fall_over_stage(uint32_t doa3_stage)
{
    int s = d2s_current();
    if (s < 0 || doa3_stage != doa3_id(s)) return 0;
    switch (doa2u_id(s)) {
    case 0x01: case 0x08: case 0x0C: case 0x0F: case 0x10: case 0x15: case 0x1A:
    case 0x22: case 0x23: case 0x28: case 0x29: return 1;
    case 0x39: return d2s_area(s) == 0;
    default: return 0;   /* 0x13: kokuan.c */
    }
}
/* 2026-12-20: DOA2U's IsStageFallOverWallAllowed 0x101B80 for the current
 * imported stage and area (Koku An's and Suspension Bridge's SubStageID 0
 * only): there a fighter over the wall (state 4) falls; d2s_vault.c */
int d2s_fall_over_allowed(void)
{
    int s = d2s_current();
    if (s < 0) return 0;
    switch (doa2u_id(s)) {
    case 0x01: case 0x08: case 0x0C: case 0x0F: case 0x10: case 0x15: case 0x1A:
    case 0x22: case 0x23: case 0x28: case 0x29: return 1;
    case 0x13: case 0x39: return d2s_area(s) == 0;
    default: return 0;
    }
}
/* 2026-12-24: DOA3's type 0xD is an imported stage's low fall-over wall (the
 * converter's RAIL, doa2u_stage.c; no other type becomes 0xD). DOA3 judges
 * 0xC / 0xD / 0x18 walls by stage: on Lorelei they are low, on a stage it does
 * not know full. Low means: the splat is the bend over the wall (row 7,
 * 0xAB240), the wall searches for moves that need a full wall skip it
 * (0xAB2E0), and only the wall throws marked for low walls (0x21E3F8 +0x11)
 * connect (0xAB380). DOA2U goes by the height: 0x1062E0, 0x106360. */
int d2s_low_rail(uint32_t type)
{
    return type == 0x0Du && d2s_current() >= 0;
}
/* 2026-12-24: DOA2U's 0x101CE0 (stage, SubStageID): Aerial Gardens (1, 0xF,
 * 0x10, 0x1A, 0x22, 0x23), Suspension Bridge 0x39, Crimson's top 8 in
 * SubStageID 0. There a throw toward a low fall-over wall (CheckThrownTowardWall
 * 0x104B50: up to 1.5 tall, not a side hit) in its list 0x6AC944 drops the
 * victim over it (0x10C9A0), and the stage-fall throws take a fall-over wall as
 * an open edge (0x104310). DOA3 has both for Lorelei only: 0x9B270C with the
 * list 0x2D33A0 (0xA9BD0, 0xADB40) and 0xA96A0's fall walls. */
int d2s_rail_stage(void)
{
    int s = d2s_current();
    if (s < 0) return 0;
    switch (doa2u_id(s)) {
    case 0x01: case 0x0F: case 0x10: case 0x1A: case 0x22: case 0x23: case 0x39: return 1;
    case 0x08: return d2s_area(s) == 0;
    default: return 0;
    }
}
/* rollback.495: DOA2U's keep rule for the over-the-wall state (4) on those
 * stages (ProcessWallSplatAndSlamEffects 0x107B60, DOA3 0xA8B10's gen hand
 * edit after Koku An's nk_fall_kept): kept when the fighter was hit or thrown
 * toward the wall (DOA3 0x9B25BC 2 / 4) with the impact pending (0x9B2568),
 * not a side hit (0x9B2890 0), within 3.0 of the wall (0x9B2744; Safari at
 * any distance), not the winner in the win pose (0x596A37 4, 0x5A25FE; on
 * Demon's Church's upper nobody in it), the other fighter neither in state
 * 4 nor FALLING (0x9B26BC); else state 1, a plain splat. DOA2U's companion
 * test passes (the lower tier is always loaded). The danger group
 * (0x101B10) is asked first in DOA2U, so it keeps its own path. -1: not
 * such a stage (DOA3's code runs). */
int d2s_fall_kept(uint32_t f)
{
    int s = d2s_current();
    uint32_t id, o, st;
    if (f > 1 || s < 0 || s == D2S_KOKUAN || d2s_danger_stage() || !d2s_fall_over_stage(doa3_id(s))) return -1;
    id = doa2u_id(s);
    o = f ^ 1u;
    st = MEM8(D2S_VA(0x9B25BCu) + f);
    return (st == 2 || st == 4) && MEM8(D2S_VA(0x9B2568u) + f) == 1 && MEM8(D2S_VA(0x9B2890u) + f) == 0
        && (MEMF(D2S_VA(0x9B2744u) + f * 4u) <= 3.0f || id == 0x34u)
        && !(MEM8(D2S_VA(0x596A37u)) == 4 && (f == MEM8(D2S_VA(0x5A25FEu)) || id == 0x0Cu))
        && MEM8(D2S_PLAYERS + o * 0x68u + 0x40u) != 4 && MEM8(D2S_VA(0x9B26BCu) + o) == 0;
}
/* rollback.495: DOA2U's StartWallSplatReactions 0x107550 for a fighter in
 * state 4 on those stages: FallingState FALLING, turned within 30 degrees of
 * the wall (15 on Demon's Church's upper), and splat row 2 (Opera and Demon's
 * Church's upper row 1; Suspension Bridge row 9 and no fall: left to DOA3).
 * DOA3's 0xA7990 has that branch for Lorelei (bank 0x34, row 1): the
 * override runs the call as Lorelei's with this row in row 1's place, as
 * Koku An's. 0: no such fighter. */
int d2s_fall_reaction_row(void)
{
    int s = d2s_current();
    uint32_t id, f;
    if (s < 0 || s == D2S_KOKUAN || d2s_danger_stage() || !d2s_fall_over_stage(doa3_id(s))) return 0;
    id = doa2u_id(s);
    if (id == 0x39u) return 0;
    for (f = 0; f < 2; f++)
        if (MEM8(D2S_PLAYERS + f * 0x68u + 0x40u) == 4) return id == 0x0Cu || id == 0x0Au ? 1 : 2;
    return 0;
}
/* DOA2U's move-dependent boundaries (QueryStageBoundaryAndDangerWalls
 * 0x105380, its last switch): when GetBoundaryMoveRequirementMatch 0x10B960
 * passes (the opponent in one of three throw / hold move lists against the
 * fighter), the fighter's (x, z) is tested against per-stage polyline sets
 * (QueryBoundaryPolylines 0x105080); a hit is wall type 0x11 and both
 * fighters NoMove: the roof beams and edges that stop a throw or hold
 * carried up high. DOA3 has the same rule (0xAA8C0, its stage switch on the
 * StageBank id: Ice Cave, Tao, Pancratium, Azuchi's room, ...): DOA3's
 * own move lists 0x2D2F40 / 0x2D2F90 (sub_000AC950), the same 8-byte sets
 * {float (x, z) points *, u8 count} walked by 0xAA6A0, type 9 and both
 * fighters held (0x9B2544). So an imported stage's sets are copied from
 * DOA2.xbe into guest memory and handed to DOA3's rule (rollback.484 in
 * 0xAA8C0); DOA3's move lists stand in for DOA2U's (the moves are DOA3's).
 * By DOA2U id and area (SubStageID), as 0x105380 picks them. A stage whose
 * sets depend on DOA2U's match level takes the group for the higher levels
 * (2 / 3): DOA3's lists are air throws, and those are the sets an air throw
 * always meets (the user, 2026-12-08). Yozakura: 1 picks the 5 sets at
 * 0x440A38, 2 / 3 the 4 at *0x6A8070 (0x440A40, the same less the first). */
static uint32_t s_mb[D2S_COUNT][D2S_AREAS][2];   /* guest begin, end; 0 none */
static void move_bounds_src(uint32_t id, int area, uint32_t *va, uint32_t *n)
{
    *va = *n = 0;
    switch (id) {
    case 0x13:   /* Koku An: the walkway's beams (24 sets), the courtyard's edge (1) */
        if (area == 0) { *va = 0x440878u; *n = 0x18u; }
        else           { *va = 0x440960u; *n = 1u; }
        break;
    case 0x30: { /* Yozakura, every area: the 4 sets at *0x6A8070 (match 2 / 3) */
        const uint8_t *q = (const uint8_t *)doa2u_xbe_at(0x6A8070u, 4);
        if (q) { memcpy(va, q, 4); *n = 4u; }
        break; }
    /* rollback.486, from the port docs: */
    case 0x03: if (area == 1) { *va = 0x440B78u; *n = 1u; } break;   /* White Storm lower (WHITESTORM_PORT.md) */
    case 0x29: *va = 0x440C50u; *n = 1u; break;   /* Burai Zenin */
    case 0x36: *va = 0x440C38u; *n = 1u; break;   /* Aquarium, every match level */
    case 0x37: *va = 0x440CD8u; *n = 1u; break;   /* Downtown, match >= 2 */
    /* Biolab 0x18: its one set (0x440CB8) is match level 1 only: none here.
     * rollback.487, checked again for the Biolab port: DOA3's move lists are
     * air throws, the case DOA2U meets at levels 2 / 3, so the rule above
     * (the higher levels' group) gives no set; a level-1-only set would hold
     * every DOA3 air throw, which DOA2U never does past level 1 */
    default: break;
    }
}
/* rollback.487: circular boundaries (d2s_move_bounds_circles), 16-gons */
#define MB_CIRCLES 8
#define MB_CIRCLE_PTS 17
static float s_mb_circ[D2S_COUNT][D2S_AREAS][MB_CIRCLES][3];
static uint8_t s_mb_ncirc[D2S_COUNT][D2S_AREAS];
static void move_bounds_load(int s)
{
    int a;
    for (a = 0; a < D2S_AREAS; a++) {
        uint32_t va, n, i, pts = 0, at, p, nc = s_mb_ncirc[s][a];
        const uint8_t *t = NULL;
        s_mb[s][a][0] = s_mb[s][a][1] = 0;
        move_bounds_src(doa2u_stage_info(s)->doa2u_id, a, &va, &n);
        if (n && !(t = (const uint8_t *)doa2u_xbe_at(va, n * 8u))) n = 0;
        if (!n && !nc) continue;
        for (i = 0; i < n; i++) {
            uint32_t src; memcpy(&src, t + i * 8u, 4);
            if (!doa2u_xbe_at(src, t[i * 8u + 4] * 8u)) break;
            pts += t[i * 8u + 4];
        }
        if (i < n || !(at = xbox_HeapAllocHigh((n + nc) * 8u + (pts + nc * MB_CIRCLE_PTS) * 8u, 16))) {
            fprintf(stderr, "[%s] area %d: its move boundaries could not be read\n", doa2u_stage_info(s)->tag, a);
            continue;
        }
        p = at + (n + nc) * 8u;
        for (i = 0; i < n; i++) {
            uint32_t src, c = t[i * 8u + 4];
            memcpy(&src, t + i * 8u, 4);
            memcpy((void *)XBOX_PTR(p), doa2u_xbe_at(src, c * 8u), c * 8u);
            MEM32(at + i * 8u) = p;
            MEM32(at + i * 8u + 4) = c;
            p += c * 8u;
        }
        for (i = 0; i < nc; i++) {   /* a closed 16-gon (DOA3's 0xAA6A0 walks the polyline) */
            const float *c = s_mb_circ[s][a][i];
            uint32_t k;
            MEM32(at + (n + i) * 8u) = p;
            MEM32(at + (n + i) * 8u + 4) = MB_CIRCLE_PTS;
            for (k = 0; k < MB_CIRCLE_PTS; k++, p += 8u) {
                float t2 = (float)(k % 16u) * (6.2831853f / 16.0f);
                MEMF(p) = c[0] + c[2] * cosf(t2);
                MEMF(p + 4) = c[1] + c[2] * sinf(t2);
            }
        }
        s_mb[s][a][0] = at;
        s_mb[s][a][1] = at + (n + nc) * 8u;
    }
}
void d2s_move_bounds_circles(int s, int area, const float (*xzr)[3], int n)
{
    if (s < 0 || s >= D2S_COUNT || area < 0 || area >= D2S_AREAS) return;
    if (n > MB_CIRCLES) n = MB_CIRCLES;
    if (n < 0) n = 0;
    if (n) memcpy(s_mb_circ[s][area], xzr, (size_t)n * sizeof *xzr);
    s_mb_ncirc[s][area] = (uint8_t)n;
}
int d2s_move_bounds(uint32_t *begin, uint32_t *end)
{
    int s = d2s_current(), a;
    if (s < 0) return 0;
    a = d2s_area(s);
    if (a < 0 || a >= D2S_AREAS || !s_mb[s][a][0]) return 0;
    *begin = s_mb[s][a][0];
    *end = s_mb[s][a][1];
    return 1;
}
static const char *tag(int s) { return doa2u_stage_info(s)->tag; }
static uint32_t doa3_id(int s) { return doa2u_stage_info(s)->doa3_id; }

/* For main.c's handlers (any thread; reads only, static data): one line,
 * what the game thread was doing in the imported stages. */
void d2s_crash_context(const char *why)
{
    int s = s_crumb_stage, l = s_crumb_loaded;
    const char *w = s_crumb_where;
    if (!doa3_log_enabled()) return;
    if (s >= 0 && s < D2S_COUNT)
        fprintf(stderr, "[D2S-CRASH] %s: game thread in 2U stage %s (DOA3 0x%02X), %s; frame %u, %u bad access(es) skipped in stage code\n",
                why, tag(s), doa3_id(s), w ? w : "?", d2s_live_frames, s_crumb_skips);
    else if (l >= 0 && l < D2S_COUNT)
        fprintf(stderr, "[D2S-CRASH] %s: not in 2U stage code; last 2U stage loaded %s (DOA3 0x%02X, slot %u); frame %u, %u bad access(es) skipped in stage code\n",
                why, tag(l), doa3_id(l), s_crumb_loaded_slot, d2s_live_frames, s_crumb_skips);
    else
        fprintf(stderr, "[D2S-CRASH] %s: no 2U stage loaded\n", why);
    fflush(stderr);
}
/* main.c's fault handler, after it skipped a bad guest access: logged
 * (the first 32) when it happened in stage code, which otherwise goes on
 * with the corruption unreported. Logged as the offset in DOA3.exe
 * (DOA3.map / DOA3.pdb name the function). */
void d2s_crash_skip(unsigned long long rip, uint32_t guest_va, int is_write)
{
    int s = s_crumb_stage;
    const char *w = s_crumb_where;
    unsigned n;
    if (s < 0 || s >= D2S_COUNT) return;
    n = ++s_crumb_skips;
    if (n > 32 || !doa3_log_enabled()) return;
    fprintf(stderr, "[D2S-SKIP] %s, %s: bad %s of guest 0x%08X skipped at DOA3.exe+0x%llX, g_esp %08X, frame %u%s\n",
            tag(s), w ? w : "?", is_write ? "write" : "read", guest_va,
            rip - (unsigned long long)(uintptr_t)GetModuleHandleA(NULL), esp, d2s_live_frames,
            n == 32 ? " (no more of these are logged)" : "");
    fflush(stderr);
}
static uint8_t s_var[D2S_COUNT];   /* rollback.487: the stage's variant (d2s_variant_select) */
/* the DOA2U id of the stage's variant now: its lights, fog, fighter lights,
 * SE records and rooms (Miyama's seasons 0x3F-0x41) */
static uint32_t doa2u_id(int s) { return s_var[s] ? doa2u_stage_variant_doa2u_id(s, s_var[s]) : doa2u_stage_info(s)->doa2u_id; }
static uint32_t max_id(void)
{
    uint32_t m = 0x4Du;
    int s;
    for (s = 0; s < D2S_COUNT; s++) if (s_ok[s] && doa3_id(s) > m) m = doa3_id(s);
    return m;
}

/* DOA3_YOZ_DEBUG (testing): bits that skip parts of the draw (yozakura.c DBG_*). */
unsigned d2s_dbg(void)
{
    static int s_v = -1;
    if (s_v < 0) { const char *v = getenv("DOA3_YOZ_DEBUG"); s_v = v && *v ? (int)strtoul(v, NULL, 0) : 0; }
    return (unsigned)s_v;
}
int d2s_test(void)
{
    if (s_test < 0) {
        const char *v = getenv("DOA3_YOZAKURA_STORY");
        s_test = v && *v && strcmp(v, "0") ? 1 : 0;
    }
    return s_test;
}

/* Offline only: never in a netplay session, its replays or the title data
 * redirect (the same guard as the DOA2U costumes' when a session lacks them). */
static int allowed(void)
{
    extern int xbox_path_netplay_profile(void);
    if (xbox_path_title_redirect_on()) return 0;
    if (xbox_path_netplay_profile()) return 0;
    return 1;
}

/* ── Stage Select art: DOA2U's own ─────────────────────────────────────── */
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
void d2s_make_texture(uint32_t res, uint32_t data, unsigned fmt, unsigned lw, unsigned lh)
{
    MEM32(res + 0) = 0x00040001u;
    MEM32(res + 4) = data & 0x07FFFFFFu;   /* rollback.490: 27 bits, as the host's NV2A reads them (the low heap runs to 80 MB) */
    MEM32(res + 8) = 0;
    MEM32(res + 12) = 0x2Au | (fmt << 8) | (1u << 16) | (lw << 20) | (lh << 24);
    MEM32(res + 16) = 0;
}
/* rollback.490: see d2s.h */
#define SLOT_XPR_SIZE 0x700000u   /* a slot's xpr buffer: DOA3's 0xE00000 block (0x17BA4B), slot 1 at + 0x700000 */
uint32_t d2s_slot_scratch(uint32_t off, uint32_t size)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX) & 1u, xpr = MEM32(A_SLOT_FILES + slot * 12u), at;
    if (!xpr || memcmp((const void *)XBOX_PTR(xpr), "XPR0", 4) != 0) return 0;
    at = (xpr + MEM32(xpr + 4u) + 0xFFFu) & ~0xFFFu;   /* past the file (XPR0 +4: its size) */
    at += off;
    if (at + size > xpr + SLOT_XPR_SIZE || at + size > 0x04000000u) return 0;
    return at;
}
/* the bytes free past the drawn slot's xpr file (0 none) */
uint32_t d2s_slot_room(void)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX) & 1u, xpr = MEM32(A_SLOT_FILES + slot * 12u), at;
    if (!xpr || memcmp((const void *)XBOX_PTR(xpr), "XPR0", 4) != 0) return 0;
    at = (xpr + MEM32(xpr + 4u) + 0xFFFu) & ~0xFFFu;
    return at < xpr + SLOT_XPR_SIZE ? xpr + SLOT_XPR_SIZE - at : 0u;
}

/* The sprite table, moved once with two sprites a stage after DOA3's. */
#define SPR_LOGO (SPRITES + 2u * D2S_COUNT)   /* after the stages' name and preview pairs: DOA2U's logo */
static uint32_t sprite_table(void)
{
    static uint32_t s_tab_at;
    if (!s_tab_at && (s_tab_at = xbox_HeapAllocHigh((SPR_LOGO + 1u) * 12u, 16)) != 0) {
        memset((void *)XBOX_PTR(s_tab_at), 0, (SPR_LOGO + 1u) * 12u);
        memcpy((void *)XBOX_PTR(s_tab_at), (const void *)XBOX_PTR(g_sprite_rects), SPRITES * 12u);
        g_sprite_rects = s_tab_at;
    }
    return s_tab_at;
}
/* A stage's Stage Select name and preview: DOA2U's own (doa2u_stage.c, from
 * its Stage Select sprites), as two textures of ours and the stage's two
 * sprites, named by its row (`row`: +4 name sprite, +6 preview). Left as the
 * template's (Forest's) when the art cannot be read. */
static void stage_select_art(int s, uint32_t row)
{
    static uint8_t name[D2S_NAME_W * D2S_NAME_H], prev[D2S_PREV_W * D2S_PREV_H * 4];
    /* rollback.490: the texels in the low heap's top (64-80 MB, reserved
     * there: xbox_HeapReserveTop). Our headers are never registered
     * (D3DResource_Register 0x1E0900 masks to 26 bits), d2s_make_texture
     * writes the 27-bit address the host's NV2A reads. Under 64 MB, where
     * they were, 36 KB a stage for the whole session ran DOA3's own blocks
     * past 64 MB once every stage registered (Ray House's art on had none,
     * a Tag match corrupted memory). Not the high heap (0x05000000+): past
     * the NV2A's 27 bits. The headers, slots and sprite table are only read
     * by the CPU. */
    const uint32_t name_at = 0, prev_at = name_at + D2S_NAME_W * D2S_NAME_H,
                   size = prev_at + D2S_PREV_W * D2S_PREV_H * 4,
                   spr_name = SPRITES + 2u * (uint32_t)s, spr_prev = spr_name + 1u;
    uint32_t blk, tex, tab, res0, res1, slot0, slot1, u, v;
    if (!doa2u_stage_select_art(s, name, prev)) return;
    blk = xbox_HeapAllocHigh(0x80, 16);   /* 2 headers, 2 slots */
    tex = xbox_HeapReserveTop(size, 0x1000);
    tab = sprite_table();
    if (!blk || !tex || !tab || tex + size > 0x05000000u) {
        fprintf(stderr, "[%s] stage select art: no memory; Forest's name and preview kept\n", tag(s));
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
    d2s_make_texture(res0, tex + name_at, 0x19 /* A8 */, 8, 4);          /* 256 x 16 */
    d2s_make_texture(res1, tex + prev_at, 0x06 /* A8R8G8B8 */, 7, 6);    /* 128 x 64 */
    MEM32(slot0) = res0; MEM32(slot0 + 4) = 0;
    MEM32(slot1) = res1; MEM32(slot1 + 4) = 0;
    /* the name strip as DOA2U's (205 x 14; DOA3's are 149 wide, see
     * d2s_select_name_pos), the preview as DOA3's previews (90 x 64) */
    MEM16(tab + spr_name * 12u + 0) = 0;  MEM16(tab + spr_name * 12u + 2) = 0;
    MEM16(tab + spr_name * 12u + 4) = D2S_NAME_COLS; MEM16(tab + spr_name * 12u + 6) = 14;
    MEM32(tab + spr_name * 12u + 8) = (uint32_t)((int32_t)(slot0 - A_SPRITE_SLOTS) / 8);   /* the game only computes 0x5A75A0 + slot * 8 */
    MEM16(tab + spr_prev * 12u + 0) = 0;  MEM16(tab + spr_prev * 12u + 2) = 0;
    MEM16(tab + spr_prev * 12u + 4) = 90; MEM16(tab + spr_prev * 12u + 6) = 64;
    MEM32(tab + spr_prev * 12u + 8) = (uint32_t)((int32_t)(slot1 - A_SPRITE_SLOTS) / 8);
    MEM16(row + 4) = (uint16_t)spr_name;
    MEM16(row + 6) = (uint16_t)spr_prev;
    fprintf(stderr, "[%s] stage select: DOA2U's name and preview as sprites 0x%X / 0x%X (texels at %08X, table at %08X)\n",
            tag(s), spr_name, spr_prev, tex, tab);
    fflush(stderr);
}

/* The user, 2026-12-23: Stage Select shows DOA2U's logo for an imported
 * stage, where a DOA3 stage has the world map (0xD1F10 draws the element at
 * 0x29BB2C: {sprite 0x36D, x 57, y 67, layer, alpha, brightness}) and its
 * marker. The logo is an element of ours with a sprite of its own, at
 * DOA2U's size, its letters' left edge (column 21) at the map's. */
#define A_SELECT_MAP D2S_VA(0x29BB2Cu)
static uint32_t s_logo_elem;
static void stage_select_logo(void)
{
    static uint8_t img[D2S_LOGO_W * D2S_LOGO_H * 4];
    const uint32_t size = sizeof img;
    uint32_t blk, tex, tab, r, u, v;
    if (s_logo_elem) return;
    if (!doa2u_stage_logo_art(img)) {
        fprintf(stderr, "[DOA2U STAGES] stage select: DOA2U's logo cannot be read; the world map kept\n");
        return;
    }
    blk = xbox_HeapAllocHigh(0x40, 16);   /* header, slot, element */
    tex = xbox_HeapReserveTop(size, 0x1000);   /* the low heap's top, as the names (above) */
    tab = sprite_table();
    if (!blk || !tex || !tab || tex + size > 0x05000000u) {
        fprintf(stderr, "[DOA2U STAGES] stage select logo: no memory; the world map kept\n");
        return;
    }
    for (v = 0; v < D2S_LOGO_H; v++)
        for (u = 0; u < D2S_LOGO_W; u++)
            memcpy((void *)XBOX_PTR(tex + swizzle(u, v, D2S_LOGO_W, D2S_LOGO_H) * 4u), img + (v * D2S_LOGO_W + u) * 4u, 4);
    d2s_make_texture(blk, tex, 0x06 /* A8R8G8B8 */, 8, 6);   /* 256 x 64 */
    MEM32(blk + 0x20u) = blk; MEM32(blk + 0x24u) = 0;
    r = tab + SPR_LOGO * 12u;
    MEM16(r + 0) = 0; MEM16(r + 2) = 0; MEM16(r + 4) = D2S_LOGO_W; MEM16(r + 6) = D2S_LOGO_H;
    MEM32(r + 8) = (uint32_t)((int32_t)(blk + 0x20u - A_SPRITE_SLOTS) / 8);
    memcpy((void *)XBOX_PTR(blk + 0x30u), (const void *)XBOX_PTR(A_SELECT_MAP), 12);
    MEM32(blk + 0x30u) = SPR_LOGO;
    MEM16(blk + 0x34u) = (uint16_t)(MEM16(A_SELECT_MAP + 4u) - 21u);
    MEM16(blk + 0x36u) = (uint16_t)(MEM16(A_SELECT_MAP + 6u) + 5u);
    s_logo_elem = blk + 0x30u;
}
/* 0xD1F10 (gen hand edits): the element to draw for the highlighted row,
 * DOA3's map or DOA2U's logo; the marker goes only on the map. */
uint32_t d2s_select_map(uint32_t row)
{
    return s_logo_elem && row >= g_stage_rows + ROWS_DOA3 * 16u && row < g_stage_rows + (ROWS_DOA3 + D2S_COUNT) * 16u ? s_logo_elem : A_SELECT_MAP;
}

/* Stage Select's name draw (0xD1F10, gen hand edit): its packed position
 * (x bits 0-11, y 12-23) is the strip's left edge, x 502; a strip wider
 * than DOA3's 149 columns starts that much further left, so every name ends
 * where DOA3's do. */
uint32_t d2s_select_name_pos(uint32_t sprite, uint32_t pos)
{
    uint32_t r = g_sprite_rects + sprite * 12u, w = (uint32_t)MEM16(r + 4) - MEM16(r + 0);
    return w > 149u && w < 512u ? pos - (w - 149u) : pos;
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
 * through, so the tables move); each stage's entry lists its scripts.
 * The opcodes: DOA3 has no camera shake (2U 15, 16), screen effect (17,
 * the shots' fades) or tag (18), run as its no-op 7; it inserted a vector
 * channel op 7 and a scalar one 6, moving the later ones up by one. */
#define X_CAM_TABLES   0x62E470u   /* {table, count?} x 5 */
#define X_STAGE_CAMS   0x63FC90u
#define A_CAM_TABLES   D2S_VA(0x3DCAFCu)
#define FLYBY_MAX_NEW  32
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
            fprintf(stderr, "[DOA2U STAGES] flyby: DOA2U script %u:%u, op %u at +0x%X not converted\n", k, id, op, n * 4u);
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
/* every ready stage's scripts, then the tables and the camera lists, moved once */
static void stage_select_flyby(void)
{
    const uint32_t old_n = 0x4Eu - 0x32u, new_n = max_id() - 0x32u + 1u;
    uint32_t tabs[5] = { 0 }, cams, k, i;
    uint32_t ids_at[D2S_COUNT] = { 0 }, count[D2S_COUNT] = { 0 };
    int s, any = 0;
    for (k = 0; k < 5; k++)
        if (MEM32(A_CAM_TABLES + k * 8u) != D2S_VA(k_cam_table[k][0])) {
            fprintf(stderr, "[DOA2U STAGES] flyby: DOA3's camera table %u is not where expected; none\n", k);
            return;
        }
    for (s = 0; s < D2S_COUNT; s++) {
        uint32_t list, n, ids;
        int32_t id[4];
        unsigned saved[5];
        if (!s_ok[s]) continue;
        list = doa2u_xbe_u32(X_STAGE_CAMS + doa2u_id(s) * 8u);
        n = doa2u_xbe_u32(X_STAGE_CAMS + doa2u_id(s) * 8u + 4u);
        if (!list || n < 1 || n > 4) {
            fprintf(stderr, "[%s] flyby: no script list in DOA2.xbe; none\n", tag(s));
            continue;
        }
        memcpy(saved, s_flyby_n, sizeof saved);
        for (i = 0; i < n; i++)
            if ((id[i] = flyby_script(0, flyby_u16(list + i * 2u))) < 0) break;
        if (i < n) {
            fprintf(stderr, "[%s] flyby: DOA2U's script %u not converted; none\n", tag(s), flyby_u16(list + i * 2u));
            memcpy(s_flyby_n, saved, sizeof saved);   /* the stage's scripts dropped (their copies stay unused) */
            continue;
        }
        if (!(ids = xbox_HeapAllocHigh(n * 2u, 16))) continue;
        for (i = 0; i < n; i++) MEM16(ids + i * 2u) = (uint16_t)id[i];
        ids_at[s] = ids; count[s] = n; any = 1;
        fprintf(stderr, "[%s] stage select: DOA2U's flyby, %u script(s), the first as DOA3's %d\n", tag(s), n, id[0]);
    }
    fflush(stderr);
    if (!any) return;
    for (k = 0; k < 5; k++) {
        uint32_t n = (k_cam_table[k][1] - k_cam_table[k][0]) / 4u;
        if (!s_flyby_n[k]) continue;
        if (!(tabs[k] = xbox_HeapAllocHigh((n + s_flyby_n[k]) * 4u, 16))) return;
        memcpy((void *)XBOX_PTR(tabs[k]), (const void *)XBOX_PTR(D2S_VA(k_cam_table[k][0])), n * 4u);
        memcpy((void *)XBOX_PTR(tabs[k] + n * 4u), s_flyby_new[k], s_flyby_n[k] * 4u);
    }
    if (!(cams = xbox_HeapAllocHigh(new_n * 8u, 16))) return;
    memset((void *)XBOX_PTR(cams), 0, new_n * 8u);   /* 0x4E..: no list, DOA3's default */
    memcpy((void *)XBOX_PTR(cams), (const void *)XBOX_PTR(g_stage_cams), old_n * 8u);
    for (s = 0; s < D2S_COUNT; s++)
        if (ids_at[s]) {
            MEM32(cams + (doa3_id(s) - 0x32u) * 8u) = ids_at[s];
            MEM32(cams + (doa3_id(s) - 0x32u) * 8u + 4u) = count[s];
        }
    for (k = 0; k < 5; k++) if (tabs[k]) MEM32(A_CAM_TABLES + k * 8u) = tabs[k];
    g_stage_cams = cams;
}

/* ── the reverb rooms: DOA2U's ───────────────────────────────────────────
 * DOA3 picks a stage's I3DL2 room (0xE8290: SetI3DL2Listener with the
 * preset at 0x2D3EB8 + room * 0x30, g_i3dl2_rooms) and its slow-motion room
 * (0xE89A0, applied by 0x8ABF0 while the game runs slower, straight through
 * SetI3DL2Listener: g_dwCurrentReverbRoom stays) from {room, slow-motion
 * room} rows by stage bank at 0x299AD8 (g_stage_rooms), up to 0x4D; a stage
 * past them read garbage ({14, 15} for 0x58: Stone Corridor, a long and
 * loud tail on the voices). DOA2U's row (0x6E3128 + bank * 8, StageWorkReset
 * 0x14C4A0 -> ApplyStageReverbRoom 0x14A0F0) names two rooms of its presets
 * (0x6A2558, the same layout); they are copied from the player's DOA2.xbe
 * after DOA3's 51 presets, and both tables move. A stage gets ROOMS_PER
 * presets: its room, its slow-motion room, its areas' rooms when DOA2U
 * switches rooms by area (Koku An: ApplyKokuAnAreaReverb 0x1EACB0 applies
 * 0x74F060[SubStageID] = 47 / 48), which d2s_area_room applies as DOA3's own
 * multi-area stages do (0x1046A0 by StageMode, through 0xA5D90: the room
 * becomes g_dwCurrentReverbRoom, which slow motion's end restores), then its
 * areas' slow-motion rooms when DOA2U's GetStageSlowMotionReverbRoom
 * (0x14A140) picks one by SubStageID (Koku An: 121 / 122; d2s_area_room
 * writes the area's into the stage's row, which 0xE89A0 reads).
 *
 * Each DOA2U preset is translated before it is stored (doa2u_room). The
 * host renders a room with corrections fitted to hardware recordings of
 * DOA3 (dsound_hle.h DS_I3DL2_*: the tail 4.3x flDecayTime, lReverb +620 mB,
 * lReflections -1100 mB). They belong to DOA3's effects image (dsstdfx.bin,
 * XDK 4134; run on xemu's DSP the same reverb decays at 1x, so the 4x is the
 * hardware's, unexplained). DOA2U downloads its own image (d:\xtalkamp.bin,
 * 0xFCD10; I3DL2 at effect 13, XTalk 14), and its rooms are written for it:
 * its slow-motion rooms ask for 5 s at +1400 mB, a 20 s tail (EAX's cap) at
 * +20 dB if DOA3's corrections applied, and Koku An's walkway (47: 1.3 s,
 * -124 mB) became a 5.6 s tail 8 dB over DOA3's loudest stage room. Both
 * games' DSOUND turn the listener into the DSP's gains the same way
 * (DOA3 0x1F874E / 0x1F8493, DOA2U 0x36BD38 / 0x36BA74: -60 dB per
 * flDecayTime at 24 kHz), so the difference is the image. Translated, a
 * DOA2U room plays at its own values. */
#define X_STAGE_ROOMS  0x6E3128u
#define X_ROOMS        0x6A2558u
#define N_ROOMS        51u        /* DOA3's presets: 24 standard, then the game's */
#define D2S_AREA_ROOMS 2u
#define ROOMS_PER      (2u + 2u * D2S_AREA_ROOMS)
#define ROOM_AT(s, k)  (N_ROOMS + ROOMS_PER * (uint32_t)(s) + (k))
#define ROOM_AREA(a)      (2u + (uint32_t)(a))
#define ROOM_AREA_SLOW(a) (2u + D2S_AREA_ROOMS + (uint32_t)(a))
#define A_CURRENT_ROOM D2S_VA(0x7FE2F0u)   /* g_dwCurrentReverbRoom */
static int s_area_rooms[D2S_COUNT];   /* the stage's area rooms were read */
static int s_area_slow[D2S_COUNT];    /* ... and its areas' slow-motion rooms */
static int32_t clamp_mb(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
/* A DOA2U DSI3DL2LISTENER (0x30 bytes) as the host must get it to play it
 * at its own values: the host's corrections for DOA3's image undone.
 * flDecayTime +0xC, lReflections +0x14, lReverb +0x1C; -10000 (off) stays. */
static void doa2u_room(uint8_t *p)
{
    float decay;
    int32_t refl, rev;
    memcpy(&decay, p + 0xC, 4);
    memcpy(&refl, p + 0x14, 4);
    memcpy(&rev, p + 0x1C, 4);
    decay /= DS_I3DL2_DECAY_SCALE;
    if (refl > -10000) refl = clamp_mb(refl - DS_I3DL2_REFLECTIONS_MB, -10000, 1000);
    if (rev > -10000) rev = clamp_mb(rev - DS_I3DL2_LATE_MB, -10000, 2000);
    memcpy(p + 0xC, &decay, 4);
    memcpy(p + 0x14, &refl, 4);
    memcpy(p + 0x1C, &rev, 4);
}
static int read_room(uint32_t r, uint8_t *p)
{
    if (r >= 0x400u || !doa2u_xbe_read(X_ROOMS + r * 0x30u, p, 0x30u)) return 0;
    doa2u_room(p);
    return 1;
}
static void stage_rooms(void)
{
    const uint32_t n = max_id() + 1u;
    uint32_t rows, presets, k;
    int s, any = 0;
    uint8_t p[D2S_COUNT][ROOMS_PER][0x30];
    int have[D2S_COUNT] = { 0 };
    memset(p, 0, sizeof p);
    for (s = 0; s < D2S_COUNT; s++) {
        uint32_t room[2];
        if (!s_ok[s]) continue;
        for (k = 0; k < 2; k++) {
            room[k] = doa2u_xbe_u32(X_STAGE_ROOMS + doa2u_id(s) * 8u + k * 4u);
            if (!read_room(room[k], p[s][k])) break;
        }
        if (k < 2) { fprintf(stderr, "[%s] reverb: DOA2U's rooms not read; none\n", tag(s)); continue; }
        have[s] = any = 1;
        fprintf(stderr, "[%s] reverb: DOA2U's rooms %u and %u (slow motion) as %u and %u, at DOA2U's values\n",
                tag(s), room[0], room[1], ROOM_AT(s, 0), ROOM_AT(s, 1));
        if (k_g[s].area_rooms) {
            for (k = 0; k < D2S_AREA_ROOMS; k++) {
                uint32_t r = doa2u_xbe_u32(k_g[s].area_rooms + k * 4u);
                if (!read_room(r, p[s][ROOM_AREA(k)])) break;
                fprintf(stderr, "[%s] reverb: area %u: DOA2U's room %u as %u\n", tag(s), k, r, ROOM_AT(s, ROOM_AREA(k)));
            }
            s_area_rooms[s] = k == D2S_AREA_ROOMS;
        }
        if (k_g[s].area_slow[0]) {
            for (k = 0; k < D2S_AREA_ROOMS; k++) {
                uint32_t r = k_g[s].area_slow[k];
                if (!read_room(r, p[s][ROOM_AREA_SLOW(k)])) break;
                fprintf(stderr, "[%s] reverb: area %u slow motion: DOA2U's room %u as %u\n", tag(s), k, r,
                        ROOM_AT(s, ROOM_AREA_SLOW(k)));
            }
            s_area_slow[s] = k == D2S_AREA_ROOMS;
        }
    }
    fflush(stderr);
    if (!any) return;
    rows = xbox_HeapAllocHigh(n * 8u, 16);
    presets = xbox_HeapAllocHigh((N_ROOMS + ROOMS_PER * D2S_COUNT) * 0x30u, 16);
    if (!rows || !presets) return;
    memset((void *)XBOX_PTR(presets), 0, (N_ROOMS + ROOMS_PER * D2S_COUNT) * 0x30u);
    memcpy((void *)XBOX_PTR(presets), (const void *)XBOX_PTR(g_i3dl2_rooms), N_ROOMS * 0x30u);
    memcpy((void *)XBOX_PTR(rows), (const void *)XBOX_PTR(g_stage_rooms), n * 8u);
    for (s = 0; s < D2S_COUNT; s++) {
        if (!have[s]) continue;
        memcpy((void *)XBOX_PTR(presets + ROOM_AT(s, 0) * 0x30u), p[s], sizeof p[s]);
        MEM32(rows + doa3_id(s) * 8u) = ROOM_AT(s, 0);
        MEM32(rows + doa3_id(s) * 8u + 4u) = ROOM_AT(s, 1);
    }
    g_i3dl2_rooms = presets;
    g_stage_rooms = rows;
}

/* The current stage's area room, applied when it is not the one playing
 * (stage setup applied the stage's own room, ROOM_AT(s, 0); slow motion
 * plays the row's second room and then g_dwCurrentReverbRoom again), and
 * the area's slow-motion room put in the stage's row. */
void d2s_area_room(int area)
{
    int s = d2s_current();
    uint32_t r;
    if (s < 0 || area < 0 || (uint32_t)area >= D2S_AREA_ROOMS) return;
    if (s_area_slow[s])
        MEM32(g_stage_rooms + doa3_id(s) * 8u + 4u) = ROOM_AT(s, ROOM_AREA_SLOW(area));
    if (!s_area_rooms[s]) return;
    r = ROOM_AT(s, ROOM_AREA(area));
    if (MEM32(A_CURRENT_ROOM) == r) return;
    esi = r;
    PUSH32(esp, 0); sub_000A5D90();   /* SetI3DL2Listener(preset r); g_dwCurrentReverbRoom = r */
}

/* ── DOA2U's lights, fog and fighter lights (by DOA2U stage id) ─────────── */
#define X_LIGHTS             0x6C9BF8u   /* + id * 0x140: stage lights (0x118570) */
#define X_FOG                0x6C9318u   /* + id * 0x20: fog (0x118C90) */
#define X_FIGHTER_LIGHTS     0x6CF4B8u   /* + id * 0x140: fighter lights in a fight (0x116C30) */
#define X_FIGHTER_LIGHTS_WIN 0x6D4D78u   /* ... and in win poses */
static int tables_load(int s)
{
    D2SStageTables *t = &s_tab[s];
    uint32_t id = doa2u_id(s);
    int ok = 1;
    ok &= doa2u_xbe_read(X_LIGHTS + id * 0x140u, t->lights, sizeof t->lights);
    ok &= doa2u_xbe_read(X_FOG + id * 0x20u, t->fog, sizeof t->fog);
    ok &= doa2u_xbe_read(X_FIGHTER_LIGHTS + id * 0x140u, t->fighter_lights, sizeof t->fighter_lights);
    ok &= doa2u_xbe_read(X_FIGHTER_LIGHTS_WIN + id * 0x140u, t->fighter_lights_win, sizeof t->fighter_lights_win);
    return ok;
}

/* The stage sound bank table (0x303B48: int per stage id, -1 none; the bank
 * is loadfile.afs entry value + 0x406, an env_*.wva) covers stages 0x32-0x4D,
 * every reader bounds-checked against 0x4D. The generated readers use
 * g_stage_envs / g_stage_env_last; the copy reaches the last imported stage,
 * whose entries are unused dmy.bins, which LoadFile serves as the stages'
 * banks (d2s_load_file). Without a bank (no env_XX.wva or game_se.wva) the
 * stage stays silent. The other stages past 0x4D stay -1: the same as out of
 * range everywhere. */
static void stage_envs(void)
{
    uint32_t t, i, last = 0x4Du;
    int s, any = 0;
    for (s = 0; s < D2S_COUNT; s++) {
        if (!s_ok[s]) continue;
        if (!doa2u_stage_se_ready(s)) {
            fprintf(stderr, "[%s] no sound bank: the stage is silent\n", tag(s));
            continue;
        }
        if (!se_tables_load(s)) fprintf(stderr, "[%s] DOA2U's stage SE records could not be read: no ambience (footsteps still play)\n", tag(s));
        any = 1;
    }
    fflush(stderr);
    if (!any || !(t = xbox_HeapAllocHigh(STAGE_ENVS_N * 4u, 16))) return;
    /* rollback.486: DOA3's two stage SE buffers (0x946320, 0x97C320: 0x36000
     * each) are smaller than DOA2U's banks; bigger ones here. Every reader
     * takes the buffer from this table (LoadFile 0x852F1, the bank slots
     * 0x2D3E7C), none assumes the size. rollback.490: in the high heap. The
     * sound is read by the host at the guest address (SetBufferData,
     * recomp_dsound.c: any address under 0x10000000), never through a
     * physical mask, and these 1.5 MB in the low heap pushed DOA3's own
     * later allocations past 64 MB, where the guest D3D's 26-bit mask
     * (0x1E0900) aliases them onto low RAM: a Tag match (four fighters)
     * corrupted memory. */
    {
        uint32_t b0 = xbox_HeapAllocHigh(D2S_SE_BANK_MAX, 0x1000), b1 = b0 ? xbox_HeapAllocHigh(D2S_SE_BANK_MAX, 0x1000) : 0;
        if (b0 && b1) {
            MEM32(A_AUDIO_BUFS + 16u) = b0;
            MEM32(A_AUDIO_BUFS + 20u) = b1;
            fprintf(stderr, "[DOA2U STAGES] stage SE buffers: 0x%08X / 0x%08X, 0x%X bytes each\n", b0, b1, D2S_SE_BANK_MAX);
        } else fprintf(stderr, "[DOA2U STAGES] no memory for the stage SE buffers: banks over 0x36000 will not load\n");
    }
    for (i = 0; i < STAGE_ENVS_N; i++) MEM32(t + i * 4u) = i <= 0x4Du ? MEM32(D2S_VA(0x303B48u) + i * 4u) : 0xFFFFFFFFu;
    for (s = 0; s < D2S_COUNT; s++)
        if (s_ok[s] && s_se_name[s]) {
            MEM32(t + doa3_id(s) * 4u) = k_g[s].env;
            if (doa3_id(s) > last) last = doa3_id(s);
        }
    /* each imported stage's bank value must be its own: FindQueuedAudioBank
     * (0x86A20) compares the low byte only */
    for (s = 0; s < D2S_COUNT; s++) {
        int o;
        if (!s_ok[s] || k_g[s].env == 0xFFFFFFFFu) continue;   /* a lower tier: the upper's bank */
        for (i = 0x32u; i <= 0x4Du; i++)
            if ((MEM32(D2S_VA(0x303B48u) + i * 4u) & 0xFFu) == (k_g[s].env & 0xFFu))
                fprintf(stderr, "[%s] sound bank value %u is DOA3 stage 0x%02X's too: the banks may mix\n", tag(s), k_g[s].env, i);
        for (o = 0; o < s; o++)
            if ((k_g[o].env & 0xFFu) == (k_g[s].env & 0xFFu)) fprintf(stderr, "[%s] sound bank value %u is %s's too\n", tag(s), k_g[s].env, tag(o));
    }
    g_stage_envs = t;
    g_stage_env_last = last;
}

/* ── the Tag jump-in points: DOA2U's ────────────────────────────────────
 * rollback.492. A mid-fight tag change (0xB2850 -> 0xB22D0) starts the
 * incoming fighter's jump (move 0x3B) from a point a stage names:
 * 0xB2460 aims from the opponent (|P| / radius, radius from 0xB2580),
 * 0xB25C0 takes the nearest of the stage's points (side alternation). Both
 * scan {int stage id, float radius, point list, int count} rows at 0x21F9A0
 * (g_tag_jumpins), up to a negative id; a stage without a row or points
 * falls back to 0xB2750 (0.6 outside the nearest wall, floor + 3). DOA2U
 * does the same (0x10BD70, 0x108810, 0x108870, fallback 0x10BC40) from its
 * table at 0x6AD790, keyed by its own stage ids; points are 16 bytes
 * {x, y, z, pad} in both. Every imported stage with a DOA2U row gets that
 * row under its DOA3 id, the points copied from DOA2.xbe. */
#define A_TAG_JUMPINS        D2S_VA(0x21F9A0u)
#define X_TAG_JUMPINS        0x6AD790u
#define TAG_JUMPIN_ROWS_MAX  64u
uint32_t g_tag_jumpins = 0x21F9A0u;

static void tag_jumpins(void)
{
    uint32_t rows[D2S_COUNT][4], old_n = 0, add = 0, i, t;
    int s;
    while (old_n < TAG_JUMPIN_ROWS_MAX && (int32_t)MEM32(A_TAG_JUMPINS + old_n * 16u) >= 0) old_n++;
    if (old_n >= TAG_JUMPIN_ROWS_MAX) {
        fprintf(stderr, "[DOA2U STAGES] tag jump-in: DOA3's table has no end where expected; DOA3's kept\n");
        return;
    }
    for (s = 0; s < D2S_COUNT; s++) {
        uint32_t want = doa2u_id(s), r, pts, n, copy;
        if (!s_ok[s]) continue;
        for (r = 0; r < TAG_JUMPIN_ROWS_MAX; r++) {
            int32_t id = (int32_t)doa2u_xbe_u32(X_TAG_JUMPINS + r * 16u);
            if (id < 0 || (uint32_t)id == want) break;
        }
        if (r == TAG_JUMPIN_ROWS_MAX || (int32_t)doa2u_xbe_u32(X_TAG_JUMPINS + r * 16u) < 0) continue;
        pts = doa2u_xbe_u32(X_TAG_JUMPINS + r * 16u + 8u);
        n = doa2u_xbe_u32(X_TAG_JUMPINS + r * 16u + 12u);
        copy = 0;
        if (pts && n >= 1 && n <= 256u) {
            if (!(copy = xbox_HeapAllocHigh(n * 16u, 16))) continue;
            if (!doa2u_xbe_read(pts, (void *)XBOX_PTR(copy), n * 16u)) { fprintf(stderr, "[%s] tag jump-in: DOA2U's points unreadable\n", tag(s)); continue; }
        } else n = 0;
        rows[add][0] = doa3_id(s);
        rows[add][1] = doa2u_xbe_u32(X_TAG_JUMPINS + r * 16u + 4u);   /* the radius, a float */
        rows[add][2] = copy;
        rows[add][3] = n;
        { float rad; memcpy(&rad, &rows[add][1], 4);
          fprintf(stderr, "[%s] tag jump-in: DOA2U's row (stage 0x%02X), radius %.2f, %u point(s)\n", tag(s), want, rad, n); }
        add++;
    }
    fflush(stderr);
    if (!add || !(t = xbox_HeapAllocHigh((old_n + add + 1u) * 16u, 16))) return;
    memcpy((void *)XBOX_PTR(t), (const void *)XBOX_PTR(A_TAG_JUMPINS), old_n * 16u);
    for (i = 0; i < add; i++) memcpy((void *)XBOX_PTR(t + (old_n + i) * 16u), rows[i], 16);
    MEM32(t + (old_n + add) * 16u) = 0xFFFFFFFFu;
    MEM32(t + (old_n + add) * 16u + 4u) = 0;
    MEM32(t + (old_n + add) * 16u + 8u) = 0;
    MEM32(t + (old_n + add) * 16u + 12u) = 0;
    g_tag_jumpins = t;
}

/* ── the fighters' start positions: DOA2U's ─────────────────────────────
 * rollback.497. DOA3 places the fighters from g_aStageStartPositions
 * 0x3038F0 + id * 8 ({u8 count, -, entries *}) for ids 0x32-0x4D and from
 * the default row 0x303B60 (both at the origin) for any other id: every
 * imported stage started at its origin. DOA2U does the same
 * (SetFightersToStartingPos 0xC9F00 through 0xC3DB0) from {u8 stage, u8
 * sub (0xFF any), u8 count, -, entries *} rows at 0x693230 (21 rows, then
 * its default 0x693414), keyed by its own ids; an entry is 16 bytes {x, z,
 * u32 angle, distance} in both. The readers (0x762B0, 0x7A370, 0x7AC92,
 * 0x7C500, PlaceFightersAtStageStart 0x7C540) take their default row from
 * d2s_start_row (gen hand edits): DOA2U's sub-0 row of an imported stage,
 * converted to DOA3's {count, entries *}. */
#define A_START_DEFAULT D2S_VA(0x303B60u)
#define X_START_ROWS    0x693230u
#define X_START_DEFAULT 0x693414u
static uint32_t s_start_row[D2S_COUNT];
static void start_rows(void)
{
    int s;
    for (s = 0; s < D2S_COUNT; s++) {
        uint32_t want = doa2u_id(s), r, row = X_START_DEFAULT, n, ents, t;
        if (!s_ok[s]) continue;
        for (r = 0; r < 0x15u; r++) {
            uint32_t a = X_START_ROWS + r * 8u, w = doa2u_xbe_u32(a);
            if ((w & 0xFFu) == want && (((w >> 8) & 0xFFu) == 0xFFu || ((w >> 8) & 0xFFu) == 0u)) { row = a; break; }
        }
        n = (doa2u_xbe_u32(row) >> 16) & 0xFFu;
        ents = doa2u_xbe_u32(row + 4u);
        if (!n || n > 64u || !ents || !(t = xbox_HeapAllocHigh(8u + n * 16u, 16))) continue;
        if (!doa2u_xbe_read(ents, (void *)XBOX_PTR(t + 8u), n * 16u)) { fprintf(stderr, "[%s] start positions: DOA2U's unreadable\n", tag(s)); continue; }
        MEM32(t) = n;
        MEM32(t + 4u) = t + 8u;
        s_start_row[s] = t;
        fprintf(stderr, "[%s] start positions: DOA2U's %s (%u): first at %.2f %.2f, angle 0x%04X, distance %.2f\n", tag(s),
                row == X_START_DEFAULT ? "default" : "row", n, MEMF(t + 8u), MEMF(t + 12u), MEM32(t + 16u) & 0xFFFFu, MEMF(t + 20u));
    }
    fflush(stderr);
}
uint32_t d2s_start_row(uint32_t id)
{
    int s;
    id &= 0xFFu;
    for (s = 0; s < D2S_COUNT; s++)
        if (s_ok[s] && s_start_row[s] && doa3_id(s) == id) return s_start_row[s];
    return A_START_DEFAULT;
}

/* LoadFile 0x85C40 (EAX the file id, the buffer on the stack): the audio
 * queue's load of a stage's bank (its dmy.bin id, into a stage SE slot's
 * buffer: 0x2D3E80[4] / [5], bank slots 5 / 6) reads its T: bank instead;
 * LoadFile opens T:\ + name for ids with bit 15. */
void d2s_load_file(void)
{
    uint32_t buf = MEM32(esp + 4u), id = eax & 0xFFFFu;
    int s;
    if (buf != MEM32(A_AUDIO_BUFS + 16u) && buf != MEM32(A_AUDIO_BUFS + 20u)) return;
    for (s = 0; s < D2S_COUNT; s++)
        if (s_se_name[s] && id == k_g[s].env + ENV_FILE_BASE) {
            eax = 0x8000u | s_se_name[s];
            fprintf(stderr, "[%s] sound bank: loading T:\\%s into 0x%08X\n", tag(s), doa2u_stage_info(s)->t_env, buf);
            fflush(stderr);
            return;
        }
}

static int s_stages_boot_on;

uint32_t d2s_names_init(uint32_t next, uint32_t max)
{
    uint32_t rows, k;
    int s, any = 0;
    s_stages_boot_on = 0;
    if (!allowed()) {
        fprintf(stderr, "[DOA2U STAGES] netplay or title data redirect: the stages are off\n");
        fflush(stderr);
        return next;
    }
    if (!dip_get(DIP_2U_STAGES) && !d2s_test()) {
        fprintf(stderr, "[DOA2U STAGES] DOA2U stages are off in settings\n");
        fflush(stderr);
        return next;
    }
    s_stages_boot_on = 1;
    if (!doa2u_stage_imported()) {
        fprintf(stderr, "[DOA2U STAGES] %s is not in the D_2U folder: the stages are off\n", DOA2U_HDD_NAME);
        fflush(stderr);
        return next;
    }
    if (!doa2u_stage_init()) return next;   /* it says why */
    /* the Stage Select table, moved where it has a row for each stage */
    rows = xbox_HeapAllocHigh((ROWS_DOA3 + D2S_COUNT) * 16u, 16);
    d2s_scratch = xbox_HeapAllocHigh(SCRATCH_SIZE, 16);
    if (!rows || !d2s_scratch) {
        fprintf(stderr, "[DOA2U STAGES] could not allocate the stage select table: the stages are off\n");
        fflush(stderr);
        return next;
    }
    /* rollback.488: the stage file table with rows past 0x5D */
    if (g_file_ids_high == A_FILE_IDS_HIGH) {
        uint32_t n = FILE_IDS_LAST - 0x32u + 1u, keep = FILE_IDS_LAST_DOA3 - 0x32u + 1u, t = xbox_HeapAllocHigh(n * 6u, 16), i;
        if (!t) {
            fprintf(stderr, "[DOA2U STAGES] could not allocate the stage file table: the stages are off\n");
            fflush(stderr);
            return next;
        }
        memcpy((void *)XBOX_PTR(t), (const void *)XBOX_PTR(A_FILE_IDS_HIGH), keep * 6u);
        for (i = keep; i < n; i++)
            memcpy((void *)XBOX_PTR(t + i * 6u), (const void *)XBOX_PTR(A_FILE_IDS_HIGH + (FILE_IDS_DMY_ROW - 0x32u) * 6u), 6);
        g_file_ids_high = t;
    }
    memcpy((void *)XBOX_PTR(rows), (const void *)XBOX_PTR(D2S_VA(0x29C960u)), ROWS_DOA3 * 16u);
    for (s = 0; s < D2S_COUNT; s++) {
        const D2SStageInfo *in = doa2u_stage_info(s);
        const char *names[3];
        uint32_t row = g_file_ids_high + (in->doa3_id - 0x32u) * 6u, r = rows + k_g[s].row * 16u;
        if (in->doa3_id < 0x4Eu || in->doa3_id > FILE_IDS_LAST) {
            fprintf(stderr, "[%s] stage id 0x%02X is outside 0x4E-0x%02X: the stage is off\n", in->tag, in->doa3_id, FILE_IDS_LAST);
            continue;
        }
        /* rollback.489: every stage registers, finished or not (the user,
         * 2026-12-09: "let all of them be selected, complete or incomplete");
         * an unported one draws its xpr in place (d2s_draw_fallback) */
        if (!doa2u_stage_ready(s)) continue;
        if (next + 3 > max) {
            fprintf(stderr, "[%s] no room in the T: name table (%u of %u)\n", in->tag, next, max);
            break;
        }
        {   D2SCrumb c = crumb(s, "boot");
            int ok = tables_load(s) && k_g[s].boot();
            crumb_back(c);
            if (!ok) {
                fprintf(stderr, "[%s] its tables could not be read from %s: the stage is off\n", in->tag, DOA2U_XBE_NAME);
                continue;
            }
        }
        move_bounds_load(s);
        names[0] = in->t_xpr; names[1] = in->t_dat; names[2] = in->t_env;
        memcpy((void *)XBOX_PTR(r), (const void *)XBOX_PTR(D2S_VA(0x29C960u) + ROW_TEMPLATE * 16u), 16);
        MEM8(r + 0) = 0;
        MEM8(r + 1) = MEM8(r + 2) = MEM8(r + 3) = in->doa3_id;
        for (k = 0; k < 3; k++) {
            char nm[16];
            memset(nm, 0, sizeof nm);
            strncpy(nm, names[k], sizeof nm - 1);
            memcpy((void *)XBOX_PTR(g_tdata_names + (next + k) * 16u), nm, 16);
        }
        /* the row was dmy.bin's (ids 0x4E-0x5D are never loaded by the game) */
        MEM16(row + 2) = (uint16_t)(0x8000u | next);
        MEM16(row + 4) = (uint16_t)(0x8000u | (next + 1));
        s_se_name[s] = next + 2;
        s_ok[s] = 1;
        any = 1;
        fprintf(stderr, "[%s] stage 0x%02X: files T:\\%s / T:\\%s / T:\\%s (names %u-%u), select row 0x%02X\n",
                in->tag, in->doa3_id, in->t_xpr, in->t_dat, in->t_env, next, next + 2, k_g[s].row);
        next += 3;
        stage_select_art(s, r);
    }
    fflush(stderr);
    if (!any) return next;
    g_stage_rows = rows;
    stage_select_logo();
    { void d2s_tiers_boot(void); d2s_tiers_boot(); }   /* rollback.487: the tier-partner and transition tables */
    /* rollback.487: Miyama's seasons (Autumn default [UP + DOWN] -> UP Spring/Summer, DOWN Winter; boss Dark excluded) */
    if (s_ok[D2S_MIYAMA]) d2s_variants_looks(D2S_MIYAMA, MI_SEASONS, mi_season_ported, mi_set_season);
    stage_select_flyby();
    stage_rooms();
    stage_envs();
    tag_jumpins();
    start_rows();
    if (s_ok[D2S_MIYAMA] && !d2s_variant_select(D2S_MIYAMA, MI_FALL) && !d2s_variant_select(D2S_MIYAMA, MI_SPRING))
        d2s_variant_select(D2S_MIYAMA, MI_WINTER);
    return next;
}

/* After 0xCD620 built the carousel (rows, then Random 0x0E): single fights'
 * lists start at row 0 (the Tag list at row 9); each imported stage whose
 * dip switch is on goes before Random. */
/* rollback.489: one switch for every imported stage (dip_switches.c),
 * latched at boot so all three installed-content toggles require a restart. */
static int dip_on(int s)
{
    return s >= 0 && s < D2S_COUNT && s_stages_boot_on;
}
/* rollback.490: the lists DOA2U puts the stage on (its select table's
 * spans, doa2u_stage_select_lists): Danger Zone, Cyclotron, Downtown, Ray
 * House and Aquarium on both, the other listed stages on the singles list;
 * a stage DOA2U never listed (Miyama) on the singles list, so it can still
 * be picked; a row's D2S_LIST_NONE (a tier pair's lower stage, a second
 * look) never; a row's own value when DOA2.xbe cannot be read. */
/* testing: DOA3_YOZTEST_LIST=1 puts DOA3_YOZTEST_STAGE's stage on the
 * lists (its reel, a pick from Stage Select) while it is off them in play */
static int list_test(int s)
{
    const char *v = getenv("DOA3_YOZTEST_LIST"), *st = getenv("DOA3_YOZTEST_STAGE");
    const D2SStageInfo *i = doa2u_stage_info(s);
    return v && *v == '1' && st && *st && i && strtoul(st, NULL, 16) == i->doa3_id;
}
static uint8_t stage_lists(int s)
{
    static int8_t s_l[D2S_COUNT];
    static uint8_t s_done[D2S_COUNT];
    if (k_g[s].lists == D2S_LIST_NONE) return D2S_LIST_NONE;
    /* the user (2026-12-09): the multi-tier stages (Shrine onward) off the
     * lists until their ports are taken up again */
    /* rollback.495 let Aerial Gardens (day) through; the user (2026-12-10):
     * off again for now, with the other multi-tier stages; the user
     * (2026-12-20): Aerial Gardens (day) back on, its lower tier reached by
     * falling (its row's D2S_LIST_NONE); the user (2026-12-20, later):
     * off again, with the other multi-tier stages; the user (2026-12-23):
     * unlocked, the day stage as on 2026-12-20; the user (2026-12-24):
     * Safari on, its port finished; the same day, Dragon Hill (its lower tier
     * reached by falling: D2S_DRAGONHILL_LOWER stays off) and Great Wall */
    if (s >= D2S_SHRINE && s != D2S_AERIAL_DAY && s != D2S_SAFARI && s != D2S_DRAGONHILL &&
        s != D2S_GREATWALL && !list_test(s)) return D2S_LIST_NONE;
    /* the user (2026-12-10): Danger Zone and Biolab off the lists, not
     * ready to ship */
    if (s == D2S_DANGERZONE || s == D2S_BIOLAB) return D2S_LIST_NONE;
    if (!s_done[s]) {
        s_done[s] = 1;
        s_l[s] = (int8_t)doa2u_stage_select_lists(s);
        fprintf(stderr, "[%s] DOA2U's Stage Select: %s\n", tag(s),
                s_l[s] < 0 ? "not read (the row's lists kept)" : s_l[s] == 0 ? "no row (singles)" :
                s_l[s] == 3 ? "singles and Tag" : s_l[s] == 1 ? "singles" : "Tag");
    }
    if (s_l[s] < 0) return k_g[s].lists ? k_g[s].lists : D2S_LIST_SINGLES;
    return s_l[s] ? (uint8_t)s_l[s] : D2S_LIST_SINGLES;
}
void d2s_stage_list(void)
{
    uint32_t n = MEM8(A_STAGE_COUNT), i;
    static unsigned s_logged;
    int s;
    int tag_list;
    if (n < 2 || n > 30) return;
    /* the singles list starts at row 0, the Tag list at row 9 (0x29CA54's
     * spans; DOA2U's: 0x6E22A4 {0, 21} singles, {16, 5} Tag) */
    if (MEM8(A_STAGE_ORDER + n - 1) != ROW_RANDOM) return;
    if (MEM8(A_STAGE_ORDER) == 0) tag_list = 0;
    else if (MEM8(A_STAGE_ORDER) == 9) tag_list = 1;
    else return;
    for (s = 0; s < D2S_COUNT; s++) {
        uint8_t l = stage_lists(s);
        if (!(l & (tag_list ? D2S_LIST_TAG : D2S_LIST_SINGLES))) continue;
        /* rollback.488: up to 48 positions (g_abStageSelectOrder has 124 free
         * bytes to 0x9B7740; doa3_stage_initial_cursor searches as far) */
        if (!s_ok[s] || !dip_on(s) || n >= 47) continue;
        for (i = 0; i < n; i++) if (MEM8(A_STAGE_ORDER + i) == k_g[s].row) break;
        if (i < n) continue;
        MEM8(A_STAGE_ORDER + n - 1) = k_g[s].row;
        MEM8(A_STAGE_ORDER + n) = (uint8_t)ROW_RANDOM;
        MEM8(A_STAGE_COUNT) = (uint8_t)(n + 1);
        SET_LO8(eax, (uint8_t)(LO8(eax) + 1));   /* the builder returns the stage count */
        n++;
        if (s_logged++ < 8) {
            fprintf(stderr, "[%s] stage select: row 0x%02X added to the %s list (%u stages and Random)\n", tag(s), k_g[s].row,
                    tag_list ? "Tag" : "singles", n - 1);
            fflush(stderr);
        }
    }
}

/* 2026-12-23: the list is built at the mode's setup, before Character
 * Select, so the dip switch changed since then was not seen until the mode
 * was entered again. Entering Stage Select (0xD7660) builds the imported
 * rows again; the cursor stays on its row, or goes to Random when that row
 * is gone. The carousel is set up again as InitStageList (0xD8470) does. */
int d2s_stage_list_row(uint32_t pos)   /* the row at a list position, -1 no list */
{
    uint32_t n = MEM8(A_STAGE_COUNT);
    if (n < 2 || n > 48 || pos >= n || MEM8(A_STAGE_ORDER + n - 1) != ROW_RANDOM) return -1;
    return MEM8(A_STAGE_ORDER + pos);
}
int d2s_stage_list_find(int row)   /* its position now; Random's when an imported row is gone, -1 a DOA3 row not listed */
{
    uint32_t n = MEM8(A_STAGE_COUNT), i;
    if (row < 0 || d2s_stage_list_row(0) < 0) return -1;
    for (i = 0; i < n; i++) if (MEM8(A_STAGE_ORDER + i) == (uint8_t)row) return (int)i;
    return row >= (int)ROWS_DOA3 ? (int)n - 1 : -1;
}
void d2s_stage_list_refresh(void)
{
    uint32_t sv[6] = { eax, ebx, ecx, edx, esi, edi }, sp = esp, n = MEM8(A_STAGE_COUNT), i, k = 0;
    uint8_t was[48];
    int row, pos;
    if (d2s_stage_list_row(0) < 0) return;
    /* Fresh Stage Select entry starts Miyama at its default Autumn variant
     * (matching the Autumn thumbnail & Beach's fresh-entry behavior); moving
     * left/right inside Stage Select preserves whichever season was picked. */
    if (s_ok[D2S_MIYAMA] && !d2s_variant_select(D2S_MIYAMA, MI_FALL) &&
        !d2s_variant_select(D2S_MIYAMA, MI_SPRING))
        d2s_variant_select(D2S_MIYAMA, MI_WINTER);
    row = d2s_stage_list_row(MEM8(A_STAGE_CURSOR));
    for (i = 0; i < n; i++) was[i] = MEM8(A_STAGE_ORDER + i);
    for (i = 0; i < n; i++) if (was[i] < ROW_RANDOM) MEM8(A_STAGE_ORDER + k++) = was[i];
    MEM8(A_STAGE_ORDER + k) = (uint8_t)ROW_RANDOM;
    MEM8(A_STAGE_COUNT) = (uint8_t)(k + 1);
    d2s_stage_list();
    eax = sv[0];
    if (MEM8(A_STAGE_COUNT) == n) {
        for (i = 0; i < n && MEM8(A_STAGE_ORDER + i) == was[i]; i++) ;
        if (i == n) return;
    }
    pos = d2s_stage_list_find(row);
    if (pos < 0) pos = MEM8(A_STAGE_COUNT) - 1;
    MEM8(A_STAGE_CURSOR) = (uint8_t)pos;
    PUSH32(esp, 0);
    PUSH32(esp, 0x71);
    PUSH32(esp, 5);
    edx = MEM8(A_STAGE_COUNT);
    esi = A_STAGE_CAROUSEL;
    SET_LO8(ebx, (uint8_t)pos);
    PUSH32(esp, 0); sub_000D8060();
    esp = sp;
    eax = sv[0]; ebx = sv[1]; ecx = sv[2]; edx = sv[3]; esi = sv[4]; edi = sv[5];
    fprintf(stderr, "[STAGE] the DOA2U stage switch changed: %u stages and Random (was %u), cursor %d\n",
            MEM8(A_STAGE_COUNT) - 1u, n - 1u, pos);
    fflush(stderr);
}

/* ── the random picks (2026-12-20) ──────────────────────────────────────
 * The imported stages a random pick may give: those the Stage Select lists
 * (stage_lists, the same lists, so a stage DOA2U never offered for Tag
 * never comes out of a Tag pick), by DOA3 id. DOA3's own picks draw from
 * its fixed pools (docs/STAGE_SELECTION_AND_REPLAY.md, section 3): Story's
 * random fights and Time Attack's (FillStageListFromPool 0x7E290 over the
 * pool 0x303488), Tag Battle's and Time Attack Tag's (0x77390 / 0x776D0,
 * the Tag pool 0x3034B8, all five in turn) and the rematch Random re-roll
 * (GetNextFightStage 0x77DC0 -> PickRandomIndexNoRepeat 0x7E0F0 over
 * 0x3034D0 / 0x3034B8). Each draws here over DOA3's pool and these, one
 * stage as likely as another, with the game's rand() 0x1B7C48 (the same
 * state as DOA3's draws, so a replay or a peer draws the same). */
#define A_POOL_PTR   D2S_VA(0x5B1438u)   /* FillStageListFromPool's pool */
#define A_POOL_USED  D2S_VA(0x5B1404u)   /* its used flags, by pool position */
#define A_POOL_LEFT  D2S_VA(0x5B1484u)   /* its unused count */
#define DOA3_POOL    D2S_VA(0x303488u)   /* Story / Time Attack, 0xFF-ended */
#define DOA3_TAG_POOL D2S_VA(0x3034B8u)  /* Tag, 0xFF-ended */
#define A_FIGHT_LIST D2S_VA(0x5B1440u)   /* g_abStoryStageList */
static int random_pool(int tag, uint8_t *ids, int cap)
{
    int s, n = 0;
    for (s = 0; s < D2S_COUNT && n < cap; s++) {
        uint8_t l = stage_lists(s);
        if (l == D2S_LIST_NONE || !(l & (tag ? D2S_LIST_TAG : D2S_LIST_SINGLES)) || !s_ok[s] || !dip_on(s)) continue;
        ids[n++] = (uint8_t)doa3_id(s);
    }
    return n;
}
static int is_story_mode(void)
{
    return MEM8(A_GAME_MODE) == 2u;
}
static uint32_t game_rand(void)   /* rand() 0x1B7C48 (EU 0x1B85B8), the game's state (not drawing) */
{
    extern void eu_sub_001B85B8(void);
    uint32_t sv[6] = { eax, ebx, ecx, edx, esi, edi }, sp = esp, r;
    PUSH32(esp, 0);
    if (DOA3_IS_PAL()) eu_sub_001B85B8(); else sub_001B7C48();
    r = eax & 0x7FFFu;
    esp = sp;
    eax = sv[0]; ebx = sv[1]; ecx = sv[2]; edx = sv[3]; esi = sv[4]; edi = sv[5];
    return r;
}
static int list_has(uint32_t list, uint32_t n, uint8_t id)
{
    uint32_t i;
    for (i = 0; i < n; i++) if (MEM8(list + i) == id) return 1;
    return 0;
}
/* FillStageListFromPool 0x7E290 (list, n) on DOA3's stage pool: DOA3's
 * first pass (the list's fixed stages marked used), then each random (0xFF)
 * entry over the pool's unused stages and the imported ones not in the list
 * yet. 0: not the stage pool, Story mode, or no imported stage
 * (DOA3's code runs). */
int d2s_random_fill(uint32_t list, uint32_t n)
{
    uint8_t imp[48], fr[48];
    uint32_t i, k, left, nf, r;
    int m, j;
    if (is_story_mode()) return 0;
    if (MEM32(A_POOL_PTR) != DOA3_POOL || (m = random_pool(0, imp, 48)) <= 0) return 0;
    n &= 0xFFu;
    for (i = 0; i < n; i++) {
        uint8_t st = MEM8(list + i);
        if (st == 0xFFu) continue;
        for (k = 0; MEM8(DOA3_POOL + k) != 0xFFu; k++)
            if (MEM8(DOA3_POOL + k) == st) {
                if (!MEM8(A_POOL_USED + k)) { MEM8(A_POOL_USED + k) = 1; MEM8(A_POOL_LEFT) = (uint8_t)(MEM8(A_POOL_LEFT) - 1u); }
                break;
            }
    }
    for (i = 0; i < n; i++) {
        if (MEM8(list + i) != 0xFFu) continue;
        left = MEM8(A_POOL_LEFT);
        for (nf = 0, j = 0; j < m; j++) if (!list_has(list, n, imp[j])) fr[nf++] = imp[j];
        if (!left && !nf) { MEM8(list + i) = 0; continue; }
        r = game_rand() % (left + nf);
        if (r < left) {
            for (k = 0; MEM8(DOA3_POOL + k) != 0xFFu; k++)
                if (!MEM8(A_POOL_USED + k) && r-- == 0) break;
            MEM8(list + i) = MEM8(DOA3_POOL + k);
            MEM8(A_POOL_USED + k) = 1;
            MEM8(A_POOL_LEFT) = (uint8_t)(left - 1u);
        } else MEM8(list + i) = fr[r - left];
    }
    if (d2s_test()) {
        fprintf(stderr, "[D2S] random stages:");
        for (i = 0; i < n; i++) fprintf(stderr, " %02X", MEM8(list + i));
        fprintf(stderr, " (%d imported in the pool)\n", m);
        fflush(stderr);
    }
    return 1;
}
/* after Tag Battle's / Time Attack Tag's setup (0x77390 / 0x776D0) built
 * its five fights (all of DOA3's Tag pool in a random order): five of the
 * Tag pool and the imported Tag stages, none twice */
void d2s_random_tag_list(void)
{
    uint8_t pool[64];
    uint32_t n = 0, i, r;
    int m;
    if (is_story_mode()) return;
    for (i = 0; MEM8(DOA3_TAG_POOL + i) != 0xFFu && n < 16; i++) pool[n++] = MEM8(DOA3_TAG_POOL + i);
    if (n < 5 || (m = random_pool(1, pool + n, 48)) <= 0) return;
    n += (uint32_t)m;
    for (i = 0; i < 5; i++) {
        r = game_rand() % (n - i);
        MEM8(A_FIGHT_LIST + i) = pool[r];
        pool[r] = pool[n - 1u - i];
    }
    if (d2s_test()) {
        fprintf(stderr, "[D2S] random Tag stages: %02X %02X %02X %02X %02X (%d imported in the pool)\n", MEM8(A_FIGHT_LIST),
                MEM8(A_FIGHT_LIST + 1u), MEM8(A_FIGHT_LIST + 2u), MEM8(A_FIGHT_LIST + 3u), MEM8(A_FIGHT_LIST + 4u), m);
        fflush(stderr);
    }
}
/* GetNextFightStage 0x77DC0's rematch Random re-roll (0x7E0F0 over `count`
 * of DOA3's singles table 0x3034D0 or its Tag pool): DOA3's pick stands
 * with DOA3's share of the chances, else an imported stage of the same
 * list other than the one just played. 1 with *st replaced. */
int d2s_random_rematch(uint32_t count, uint32_t *st)
{
    uint8_t imp[48], fr[48];
    uint32_t tl = 0, nf = 0, r, cur = MEM8(A_STAGE_BANK + MEM8(A_STAGE_BANK_INDEX));
    int m, j;
    if (is_story_mode()) return 0;
    while (MEM8(DOA3_TAG_POOL + tl) != 0xFFu && tl < 64) tl++;
    if (!count || (m = random_pool(count == tl, imp, 48)) <= 0) return 0;
    for (j = 0; j < m; j++) if (imp[j] != cur) fr[nf++] = imp[j];
    if (!nf) return 0;
    r = game_rand() % (count + nf);
    if (r < count) return 0;
    *st = fr[r - count];
    return 1;
}

int d2s_current(void)
{
    int s = doa2u_stage_find(MEM8(A_STAGE_BANK + MEM8(A_STAGE_BANK_INDEX)));
    return s >= 0 && s_ok[s] ? s : -1;
}
/* 2026-12-20: DOA2U's STAGE_ID of the current imported stage (its variant's), -1 none (d2s_audio.c) */
int d2s_current_doa2u_id(void)
{
    int s = d2s_current();
    return s < 0 ? -1 : (int)doa2u_id(s);
}

/* ── ground (SetupFloorAndWalls) ──────────────────────────────────────── */
/* rollback.487: the ground's height step (DOA3's 0x2511BC, 1/1024, for its
 * own stages; the area's DOA2U HeightScaleFactor for an imported one). The
 * gen hand edits in 0xDBE20 / 0xDBFF0 / 0xDC0E0 read it (0x82220's 1/1024
 * is not a ground's). */
float g_d2s_hscale = 1.0f / 1024.0f;
static float hscale_of(const D2SGround *g)
{
    float h = g->hscale;
    if (h >= 1.0f) return 1.0f / h;   /* DOA2U divides by it (SampleHeight 0x146E90) */
    if (h > 0.0f) return h;
    return 1.0f / 1024.0f;
}
/* rollback.487: walls retyped at run time (d2s_wall_set_type), put back at
 * a round's (or a replay's) floor setup */
#define WALL_MODS 64
static struct { uint32_t at; uint8_t was; unsigned slot, epoch; } s_wmod[WALL_MODS];
static int s_nwmod;
static void walls_restore(void)
{
    while (s_nwmod > 0) {
        s_nwmod--;
        if (s_wmod[s_nwmod].epoch == d2s_slot_epoch(s_wmod[s_nwmod].slot))
            MEM8(s_wmod[s_nwmod].at) = s_wmod[s_nwmod].was;
    }
}
int  d2s_tiers_floor(int s);   /* d2s_tiers.c: the area for this floor setup; 1 a transition's (no Init) */
static int ground_put(int s);
void d2s_after_floor(void)
{
    int s = d2s_current(), trans = 0;
    g_d2s_hscale = MEMF(D2S_VA(0x2511BCu));
    if (s < 0 || !doa2u_stage_ground(s)) {
        walls_restore();
        d2s_fx_water_disown();
        s_fog_ovr_stage = -1;
        return;
    }
    if (area_follows_tier(s)) {
        int t = MEM8(A_TIER);
        s_area[s] = t > 0 && t < D2S_AREAS && doa2u_stage_area_section(s, t) >= 0 ? t : s_test_area[s];
    } else if (s_in_set_area) trans = 1;
    else trans = d2s_tiers_floor(s);
    if (s_in_set_area) trans = 1;   /* d2s_set_area: not a round (walls kept) */
    /* 2026-12-22: ReplayApplyStageState 0x9A250 (from ReplayPlayFrame, phase 3
     * only) re-runs SetupFloorAndWalls when a played record's bank or tier
     * differs (the replay's start, Koku An's fall). That is no round: the
     * area's ground goes in, the stage keeps its state (its replay hook gives
     * the record's) and its walls (fight state, as at the KO) */
    if (d2s_replay()) trans = 1;
    if (trans != 1) {
        s_se_reset = 1;   /* DOA2U's StageWorkReset resets the stage SE records here */
        s_reset[s] = 1;   /* ... and runs the stage's Init (d2s_take_reset) */
        /* rollback.491: no round won yet on either side: a fight's first round */
        if (!MEM8(D2S_PLAYERS + P_WINS) && !MEM8(D2S_PLAYERS + 0x68u + P_WINS)) s_fight_new[s] = 1;
        s_reset_frame_globals();
        d2s_fx_wind_reset(doa2u_id(s));   /* DOA2U StageWorkReset 0x14C4A0 calls ResetStageWind */
        d2s_shadow_scale(-1, 1.0f);
        s_fog_ovr_stage = -1;
        walls_restore();
    }
    ground_put(s);
}
void d2s_area_put(int s, int a) { if (s >= 0 && s < D2S_COUNT && a >= 0 && a < D2S_AREAS) s_area[s] = a; }
/* the area's ground into DOA3's ground block (G_*), its height step too */
static int ground_put(int s)
{
    uint32_t slot, dat, sec, base;
    int a, k;
    const D2SGround *g = doa2u_stage_ground(s);
    if (!g) return 0;
    a = s_area[s];
    g += a;
    slot = MEM8(A_STAGE_BANK_INDEX);
    dat = MEM32(A_SLOT_DAT + slot * 12u);
    k = doa2u_stage_area_section(s, a);
    if (!dat || memcmp((const void *)XBOX_PTR(dat), "LNK", 4) || k < 0 || MEM32(dat + 8) <= (uint32_t)k) {
        fprintf(stderr, "[%s] slot %u: no converted dat (0x%08X); no floor\n", tag(s), slot, dat);
        fflush(stderr);
        return 0;
    }
    sec = MEM32(dat + 0x10u + 4u * (uint32_t)k);
    base = dat + sec;
    MEM32(G_CELL) = f2u(g->cell);
    MEM32(G_REF_Y) = f2u(g->ref_y);
    MEM32(G_MIN_X) = f2u(g->min_x);
    MEM32(G_MIN_Z) = f2u(g->min_z);
    MEM32(G_MAX_X) = f2u(g->max_x);
    MEM32(G_MAX_Z) = f2u(g->max_z);
    MEM32(G_COUNT_X) = g->count_x;
    MEM32(G_COUNT_Z) = g->count_z;
    /* the converter cuts walls, so the count is the dat's */
    MEM32(G_WALLS) = (MEM32(base + 12) - MEM32(base + 8)) / 8u;
    MEM32(G_BASE) = base;
    MEM32(G_GRID) = base + MEM32(base);
    MEM32(G_VERTS) = base + MEM32(base + 4);
    MEM32(G_DEFS) = base + MEM32(base + 8);
    g_d2s_hscale = hscale_of(g);
    return 1;
}

/* ── lights and fog ───────────────────────────────────────────────────── */
/* DOA2U's per-stage tables: 4 lights of 20 dwords and the fog {mode, alpha,
 * r, g, b, start, end, density}. DOA3's own tables (0x2BCDE8, 0x2BAE48, for
 * ids 0x32-0x4D) have the same layout. */

/* LoadStageLights (0xBC530, EAX 4 light descs of 0x58 bytes): the copy its
 * ids >= 0x32 path makes (desc dwords 1 and 5 kept). */
static const uint8_t k_light_dw[20] = { 0, 2, 3, 4, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21 };
static void lights_to_descs(uint32_t d, const uint32_t *src, int full)
{
    uint32_t i, k;
    for (i = 0; i < 4; i++)
        for (k = 0; k < 20; k++)
            MEM32(d + i * 0x58u + k_light_dw[k] * 4u) = full ? src[i * 22u + k_light_dw[k]] : src[i * 20u + k];
}
int d2s_stage_lights(void)
{
    int s = d2s_current();
    if (s < 0 || (d2s_dbg() & 0x800u)) return 0;
    lights_to_descs(eax, s_tab[s].lights, 0);
    esp += 4;   /* ret */
    return 1;
}

/* rollback.495: the fighters' shadows by DOA2U's stage row.
 * DOA3: the shadow pass (0x50F30 -> 0x50FA0) takes its opacity from 0x51150:
 * a switch by stage id whose default (every imported id) eases 0x587E68 to
 * 200 of 255 (DOA3's own stages 0x3C-0x96), the texture factor's alpha over
 * the stencil volumes (0x51A40), drawn while it is below 0xFD; and its light
 * from g_adwStageDrawParams' pair (0x51080: 0x587E7C..84; the projection
 * CalculateShadowPlanePoint 0x51790 is x - Lx * h, z - Lz * h).
 * DOA2U: StageWorkReset's ApplyStageShadowDirection 0x14C430 reads
 * 0x6E29E8 + id * 0x14 {direction xyz, 0, f}: the direction normalised with
 * its elevation held to 35 degrees or more (0x62220: y 0.573576, the rest
 * 0.819152; none when y <= 0) and 0x6548F8 = (1 - f) * 255, whose
 * complement is the texture factor's alpha (0x62640: (-1 - v) << 24), drawn
 * while below 0xF1; the projection (0x62920) is x + Dx * h, z + Dz * h.
 * So for an imported stage: opacity 255 - (1 - f) * 255, Lx = -Dx, Lz = -Dz
 * (DOA3's Ly, the volume's depth axis 0x587EB0, kept), none where DOA2U has
 * none. Returns the opacity, -1 for DOA3's own stages. */
#define X_SHADOW_ROWS 0x6E29E8u
#define A_SHADOW_ALPHA D2S_VA(0x587E68u)
#define A_SHADOW_LIGHT D2S_VA(0x587E7Cu)
/* 2026-12-24: DOA2U's 0x622F0(on, frames, 0) fades the fighters' shadows
 * (0x854DA8, read by CheckFighterShadowFade 0x62520) in some places of a
 * stage: the stage steps the fade and says how strong they are now. */
static float s_shadow_k = 1.0f;
static int s_shadow_k_s = -1;
void d2s_shadow_scale(int s, float v) { s_shadow_k = v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; s_shadow_k_s = s; }
int d2s_shadow(void)
{
    int s = d2s_current(), a;
    uint32_t r;
    float d[3], f, n, h, v;
    if (s < 0 || (d2s_dbg() & 0x800u)) return -1;
    r = X_SHADOW_ROWS + doa2u_id(s) * 0x14u;
    d[0] = doa2u_xbe_f32(r); d[1] = doa2u_xbe_f32(r + 4u); d[2] = doa2u_xbe_f32(r + 8u);
    f = doa2u_xbe_f32(r + 0x10u);
    if (f > 1.0f) f = 1.0f;
    if (!(f >= 0.0f)) f = 0.0f;
    v = (1.0f - f) * 255.0f;
    if (s_shadow_k_s == s) v *= s_shadow_k;
    a = 255 - (int)v;
    n = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (!(n > 0.0f) || d[1] <= 0.0f || (255 - a) >= 0xF1) a = 0xFF;   /* DOA2U draws none: past DOA3's 0xFD */
    else {
        d[0] /= n; d[1] /= n; d[2] /= n;
        if (d[1] < 0.573576f) {
            h = sqrtf(d[0] * d[0] + d[2] * d[2]);
            if (h > 0.0f) { d[0] = d[0] / h * 0.819152f; d[2] = d[2] / h * 0.819152f; }
            d[1] = 0.573576f;
        }
        MEMF(A_SHADOW_LIGHT) = -d[0];
        MEMF(A_SHADOW_LIGHT + 8u) = -d[2];
    }
    {   /* testing: DOA3_D2S_SHADOWTEST=n forces the opacity */
        static int s_t = -2;
        if (s_t == -2) { const char *e = getenv("DOA3_D2S_SHADOWTEST"); s_t = e && *e ? atoi(e) : -1; }
        if (s_t >= 0) a = s_t;
    }
    MEM16(A_SHADOW_ALPHA) = (uint16_t)a;
    if (d2s_test()) {
        static int s_logged = -1;
        if (s_logged != s) {
            s_logged = s;
            fprintf(stderr, "[%s] shadows: DOA2U row 0x%02X, f %.3f: opacity %d, light x %.3f z %.3f (DOA3's y %.3f)\n",
                    tag(s), doa2u_id(s), f, a, MEMF(A_SHADOW_LIGHT), MEMF(A_SHADOW_LIGHT + 8u), MEMF(A_SHADOW_LIGHT + 4u));
            fflush(stderr);
        }
    }
    return a;
}

/* DOA3's active light descs (0x9B3048, 4 of 0x58 bytes), applied
 * (ApplyActiveLight 0xBBF20, CommitLights 0x180060): what DOA2U's stage code
 * does to ActiveLightDescs (0xDF44A0) and ApplyActiveLight / CommitLights. */
#define A_LIGHT_DESCS D2S_VA(0x9B3048u)
void d2s_apply_lights(const uint32_t *src, int full)
{
    uint32_t i;
    if (d2s_dbg() & 0x800u) return;
    lights_to_descs(A_LIGHT_DESCS, src, full);
    for (i = 0; i < 4; i++) { PUSH32(esp, i); PUSH32(esp, 0); sub_000BBF20(); esp += 4; }
    PUSH32(esp, 0); sub_00180060();
}

/* SetStageFog (0xBD830): the stage's fog unless a cutscene (0x598E80 == 3
 * with 0x5B1E40) or the 0xC591BC override supplies one; then ApplyFog
 * (0x180300, which returns for it). */
void d2s_apply_fog(const uint32_t *f)
{
    MEM32(D2S_VA(0xA49780)) = f[0];
    MEM32(D2S_VA(0xA49788)) = f[2];
    MEM32(D2S_VA(0xA4978C)) = f[3];
    MEM32(D2S_VA(0xA49790)) = f[4];
    MEM32(D2S_VA(0xA49794)) = f[5];
    MEM32(D2S_VA(0xA49798)) = f[6];
    MEM32(D2S_VA(0xA4979C)) = f[7];
    /* rollback.494: the return address pushed, as every guest call takes
     * it. Without it ApplyFog's RET popped 4 bytes never pushed: the guest
     * stack crept up 4 bytes a call (the Aquarium's three fog changes a
     * frame: 12), onto the high heap above it (the shimmer's texture
     * header), then a free of that header broke the guest heap (a hang in
     * RtlAllocateHeap 0x18E2DE) */
    PUSH32(esp, 0); sub_00180300();
}
/* rollback.487: a stage's fog for this frame (a flash set in its draw):
 * applied now and by SetStageFog until the next frame, over GuestStage.fog */
/* 2026-12-12: timed by d2s_live_frames, which d2s_frame advances every
 * frame, and kept to the stage that set it. It was timed by s_frames,
 * which only the test autopilot advances: in play it stayed 0, so the
 * first override ever set held for good. A stage scrolled past on the
 * Stage Select reel (Opera, Ray House, Danger Zone, Cyclotron set one) gave
 * its fog to every imported stage fought after (the user's report). */
static uint32_t s_fog_ovr[8];
static unsigned s_fog_ovr_frame = ~0u;
void d2s_fog_override(const uint32_t fog[8])
{
    memcpy(s_fog_ovr, fog, sizeof s_fog_ovr);
    s_fog_ovr_frame = d2s_live_frames;
    s_fog_ovr_stage = d2s_current();
    d2s_apply_fog(s_fog_ovr);
}
int d2s_stage_fog(void)
{
    int s = d2s_current();
    const uint32_t *f;
    if (s < 0 || (MEM8(D2S_VA(0x598E80)) == 3 && MEM8(D2S_VA(0x5B1E40))) || MEM8(D2S_VA(0xC591BC)) || (d2s_dbg() & 0x400u)) return 0;
    if (s == s_fog_ovr_stage && (s_fog_ovr_frame == d2s_live_frames || s_fog_ovr_frame + 1u == d2s_live_frames)) { d2s_apply_fog(s_fog_ovr); return 1; }
    {   D2SCrumb c = crumb(s, "fog");
        f = k_g[s].fog ? k_g[s].fog() : NULL;
        d2s_apply_fog(f ? f : s_tab[s].fog);
        crumb_back(c); }
    return 1;
}

/* LoadFighterLights (0xBC680): DOA3 reads the fighters' lights from
 * 0x2BF0E8 (fights) or 0x2C13E8 (close-ups), (id - 0x32) * 0x140, and
 * special-cases stages 0x34, 0x3D and 0x41 on the way. For an imported
 * stage it runs as stage 0x36 with that stage's two entries holding DOA2U's,
 * put back as it returns.
 * 2026-12-20, DOA2U's lighting on its stages: DOA2U (0x116C30) takes the
 * win-pose set (0x6D4D78) only in the win pose (state WINPOSE, a winner,
 * a fighter performing it), the fight set (0x6CF4B8) at every other time.
 * DOA3 takes its close-up set in its own win pose (d2s_win_pose_lights) but
 * also whenever 0xC59860 is 1 or 2, which DOA2U has no counterpart for (a
 * traced Yozakura fight had its fighters under the win set). So both of the
 * proxy's entries get the one set DOA2U's rule picks: whichever DOA3 reads,
 * the fighters are lit as in DOA2U. Genra's own set (0x2C7C98, no DOA2U
 * counterpart) is DOA3's still. */
/* DOA3's win-pose test in LoadFighterLights (0xBC8F5): 0x596A37 4 with a
 * winner (0x5A25FE 0 / 1) and either 0x596490 or that fighter on its win
 * move (state 0x59CF8B / 0x59CFF3 13, 0x9B2884's byte 1, move 0x59CF86 /
 * 0x59CFEE equal to 0x9B26D4 / 0x9B26D6). */
static int d2s_win_pose_lights(void)
{
    uint8_t w = MEM8(D2S_VA(0x5A25FEu));
    if (MEM8(D2S_VA(0x596A37u)) != 4 || w > 1) return 0;
    if (MEM8(D2S_VA(0x596490u))) return 1;
    if (MEM8(D2S_VA(0x59CF8Bu)) == 0x0D && MEM8(D2S_VA(0x9B2884u)) == 1 && MEM16(D2S_VA(0x59CF86u)) == MEM16(D2S_VA(0x9B26D4u))) return 1;
    if (MEM8(D2S_VA(0x59CFF3u)) == 0x0D && MEM8(D2S_VA(0x9B2885u)) == 1 && MEM16(D2S_VA(0x59CFEEu)) == MEM16(D2S_VA(0x9B26D6u))) return 1;
    return 0;
}
#define FL_PROXY 0x36u
#define FL_FIGHT(id) (D2S_VA(0x2BF0E8u) + ((id) - 0x32u) * 0x140u)
#define FL_CLOSE(id) (D2S_VA(0x2C13E8u) + ((id) - 0x32u) * 0x140u)
static uint8_t s_fl_saved[2][0x140];
static int s_fl_on = -1;
void d2s_fighter_lights_enter(void)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX);
    int s = d2s_current();
    s_fl_on = s >= 0 && !(d2s_dbg() & 0x800u) ? s : -1;
    if (s_fl_on < 0) return;
    memcpy(s_fl_saved[0], (const void *)XBOX_PTR(FL_FIGHT(FL_PROXY)), 0x140);
    memcpy(s_fl_saved[1], (const void *)XBOX_PTR(FL_CLOSE(FL_PROXY)), 0x140);
    {
        int w = d2s_win_pose_lights(), i, k;
        const uint32_t *src = NULL;
        if (k_g[s].fighter_lights) {   /* the stage's own now (Koku An's by area) */
            D2SCrumb c = crumb(s, "fighter lights");
            src = k_g[s].fighter_lights(w);
            crumb_back(c);
        }
        if (src) {
            for (i = 0; i < 4; i++)
                for (k = 0; k < 20; k++) MEM32(FL_FIGHT(FL_PROXY) + ((uint32_t)i * 20u + (uint32_t)k) * 4u) = src[i * 22 + k_light_dw[k]];
        } else memcpy((void *)XBOX_PTR(FL_FIGHT(FL_PROXY)), w ? s_tab[s].fighter_lights_win : s_tab[s].fighter_lights, 0x140);
        memcpy((void *)XBOX_PTR(FL_CLOSE(FL_PROXY)), (const void *)XBOX_PTR(FL_FIGHT(FL_PROXY)), 0x140);
        if (d2s_test()) {
            static int s_last = -1;
            if (s_last != w) {
                s_last = w;
                fprintf(stderr, "[%s] fighter lights: DOA2U's %s set (DOA3's close-up selector 0x%02X)\n",
                        tag(s), w ? "win-pose" : "fight", MEM8(D2S_VA(0xC59860u)));
                fflush(stderr);
            }
        }
    }
    MEM8(A_STAGE_BANK + slot) = (uint8_t)FL_PROXY;
}
void d2s_fighter_lights_leave(void)
{
    if (s_fl_on < 0) return;
    memcpy((void *)XBOX_PTR(FL_FIGHT(FL_PROXY)), s_fl_saved[0], 0x140);
    memcpy((void *)XBOX_PTR(FL_CLOSE(FL_PROXY)), s_fl_saved[1], 0x140);
    MEM8(A_STAGE_BANK + MEM8(A_STAGE_BANK_INDEX)) = (uint8_t)doa3_id(s_fl_on);
    s_fl_on = -1;
}

/* ── load (HandleStageDataLoaded: EDI stage id, EAX slot) ─────────────── */
static void stage_loaded_in_menu(uint32_t id);   /* test autopilot */
int d2s_stage_loaded(void)
{
    uint32_t slot = eax;
    int s = doa2u_stage_find(edi);
    s_slot_epoch[slot & 1u]++;   /* rollback.491: any stage's, DOA3's own too (d2s_slot_epoch) */
    stage_loaded_in_menu(edi);
    if (s < 0 || !s_ok[s]) return 0;
    MEM16(A_LOADED_BY_SLOT + slot * 2u) = (uint16_t)edi;
    s_load_new[s] |= (uint8_t)(1u << (slot & 1u));   /* rollback.490: d2s_take_load */
    /* rollback.490: the two slots hold two stages, and the one loading is
     * often not the one drawn (the next fight's, preloaded; the Stage
     * Select's highlighted one): the same stage live in the other slot keeps
     * its area (a round's floor setup sets it anyway, d2s_after_floor) */
    if (d2s_current() != s) s_area[s] = 0;
    if (d2s_test()) {   /* testing: DOA3_YOZTEST_AREA starts the fight in that area */
        const char *v = getenv("DOA3_YOZTEST_AREA");
        int a = v && *v ? atoi(v) : 0;
        if (a > 0 && a < D2S_AREAS && doa2u_stage_area_section(s, a) >= 0) s_area[s] = s_test_area[s] = a;
        /* and DOA3_YOZTEST_TID the TransitionID that led there (Aerial
         * Gardens' basin leaves out the cliff above after such a fall) */
        v = getenv("DOA3_YOZTEST_TID");
        if (v && *v) { void d2s_tid_test(int s, int tid); d2s_tid_test(s, atoi(v)); }
    }
    s_crumb_loaded_slot = slot; s_crumb_loaded = s;
    fprintf(stderr, "[%s] loaded into slot %u (xpr %08X, dat %08X, %u objects)\n", tag(s), slot,
            MEM32(A_SLOT_FILES + slot * 12u), MEM32(A_SLOT_FILES + slot * 12u + 4),
            MEM32(A_SLOT_FILES + slot * 12u) ? MEM32(MEM32(A_SLOT_FILES + slot * 12u) + 0x18) : 0u);
    fflush(stderr);
    eax = 1;
    esp += 4;   /* ret */
    return 1;
}

/* ── DOA3's draw calls ────────────────────────────────────────────────── */
void d2s_push_matrix(void)
{
    uint32_t m = MEM32(A_MATRIX_SP) - 0x40u;
    MEM32(A_MATRIX_SP) = m;
    PUSH32(esp, m); PUSH32(esp, 0); sub_0017C290(); esp += 4;          /* GetTempMatrix(m) */
}
void d2s_pop_matrix(void)
{
    uint32_t m = MEM32(A_MATRIX_SP);
    MEM32(A_MATRIX_SP) = m + 0x40u;
    PUSH32(esp, m); PUSH32(esp, 0); sub_0017C240(); esp += 4;          /* SetTempMatrix(m) */
}
void d2s_set_matrix(uint32_t m) { PUSH32(esp, m); PUSH32(esp, 0); sub_0017C240(); esp += 4; }
/* testing (DOA3_D2S_SIGHT=n): in a fall's shot, every n frames, the stage's
 * objects between the eye and its target: the triangles of each drawn object
 * (materials from +0x60: 0x1B dwords, textures 0x10 each at +0x6C, then
 * groups {strips, stream} of strips {-, first index, length - 2, cull} drawn
 * as one strip, 0x17D900) against that line */
static void sight_test(uint32_t o, float a, const char *how)
{
    static int s_every = -1;
    static unsigned s_f0;
    float e[3], d[3];
    uint32_t m, id;
    int k, nm = 0;
    if (s_every < 0) { const char *v = d2s_test() ? getenv("DOA3_D2S_SIGHT") : NULL; s_every = v ? atoi(v) : 0; }
    if (s_every <= 0 || !d2s_fall_shot() || d2s_live_frames % (unsigned)s_every) return;
    if (s_f0 != d2s_live_frames) {
        s_f0 = d2s_live_frames;
        fprintf(stderr, "[D2S] sight %u: %.2f %.2f %.2f -> %.2f %.2f %.2f\n", s_f0, d2s_eye[0], d2s_eye[1], d2s_eye[2], d2s_target[0], d2s_target[1], d2s_target[2]);
    }
    for (k = 0; k < 3; k++) { e[k] = d2s_eye[k]; d[k] = d2s_target[k] - e[k]; }
    for (id = 0; id < 0x280u; id++) if (d2s_obj_at(id) == o) break;
    for (m = o + 0x60u; MEM32(m) != 0 && MEM32(m + 4u) && nm < 64; m += MEM32(m + 4u) * 4u, nm++) {
        uint32_t end = m + MEM32(m + 4u) * 4u, g = m + 0x6Cu + (MEM32(m + 0x68u) & 7u) * 0x10u;
        while (g + 8u < end && SMEM32(g) > 0 && SMEM32(g) < 4096) {
            uint32_t n = MEM32(g), st = MEM32(g + 4u) & 3u, vb = MEM32(o + 0x14u + st * 0x10u), ib = MEM32(o + 0x1Cu + st * 0x10u), i, cull = MEM32(g + 0x14u);
            const uint8_t *v; const uint16_t *ix;
            if (!vb || !ib) break;
            v = (const uint8_t *)XBOX_PTR(MEM32(vb + 4u) & 0x03FFFFFFu); ix = (const uint16_t *)XBOX_PTR(MEM32(ib + 4u) & 0x03FFFFFFu);
            for (i = 0; i < n && g + 8u + i * 0x10u < end; i++) {
                uint32_t s = g + 8u + i * 0x10u, from = MEM32(s + 4u), cnt = MEM32(s + 8u), t;
                for (t = 0; t < cnt && t < 0x10000u; t++) {
                    float w[3][3], u1[3], u2[3], pv[3], tv[3], qv[3], det, u, vv, h;
                    int j;
                    for (j = 0; j < 3; j++) {
                        const float *p = (const float *)(v + ix[from + t + (uint32_t)j] * 0x20u);
                        for (k = 0; k < 3; k++) w[j][k] = p[0] * d2s_w.m[k] + p[1] * d2s_w.m[4 + k] + p[2] * d2s_w.m[8 + k] + d2s_w.m[12 + k];
                    }
                    for (k = 0; k < 3; k++) { u1[k] = w[1][k] - w[0][k]; u2[k] = w[2][k] - w[0][k]; tv[k] = e[k] - w[0][k]; }
                    pv[0] = d[1] * u2[2] - d[2] * u2[1]; pv[1] = d[2] * u2[0] - d[0] * u2[2]; pv[2] = d[0] * u2[1] - d[1] * u2[0];
                    det = u1[0] * pv[0] + u1[1] * pv[1] + u1[2] * pv[2];
                    if (fabsf(det) < 1e-9f) continue;
                    u = (tv[0] * pv[0] + tv[1] * pv[1] + tv[2] * pv[2]) / det;
                    if (u < 0.0f || u > 1.0f) continue;
                    qv[0] = tv[1] * u1[2] - tv[2] * u1[1]; qv[1] = tv[2] * u1[0] - tv[0] * u1[2]; qv[2] = tv[0] * u1[1] - tv[1] * u1[0];
                    vv = (d[0] * qv[0] + d[1] * qv[1] + d[2] * qv[2]) / det;
                    if (vv < 0.0f || u + vv > 1.0f) continue;
                    h = (u2[0] * qv[0] + u2[1] * qv[1] + u2[2] * qv[2]) / det;
                    if (h > 0.0f && h < 1.0f)
                        fprintf(stderr, "[D2S]   sight: object %03X (%s, alpha %.2f) material %d alpha %u cull %X at %.2f, %s\n", id, how, a, nm, MEM16(m + 8u),
                                cull, h, (det > 0.0f) == !(t & 1u) ? "+" : "-");
                }
            }
            g += 8u + n * 0x10u;
            if (SMEM32(g) > 0) g -= 0u;
            break;
        }
    }
    fflush(stderr);
}
void d2s_draw_object(uint32_t obj, float a)
{
    if (!obj) return;
    sight_test(obj, a, "last");
    ecx = obj;
    PUSH32(esp, f2u(a)); PUSH32(esp, 0); sub_0017DD20();                 /* thiscall, ret 4 */
}
/* 0x17D900 (EAX the object), what DOA3's stages draw with: materials of
 * alpha word 0 are drawn there and then, under the device's current states,
 * 1 and 3 go to the stage list (0xC58A90, run first at the flush), 2 to the
 * depth-sorted list. So the stage is down before the fighters and their
 * shadows, which land only where it wrote the stencil. */
static void added_mark_queued(uint32_t o);   /* added glows ahead of the fighters' blended parts (below) */
void d2s_draw_stage_object(uint32_t obj)
{
    if (!obj) return;
    sight_test(obj, 1.0f, "now");
    added_mark_queued(obj);   /* its blended materials go to the stage list, ahead of the sorted one */
    eax = obj;
    PUSH32(esp, 0); sub_0017D900();
}
/* Faded objects (2U's DrawObjectEx) go through DrawStageObject, which does
 * not draw: it appends to the frame's last render list (0xAD8A78, run by
 * 0x180730 after the fighters and their shadows), and each object's header
 * keeps its matrix, alpha, lights and the blend factors from their caches
 * (0x1EB068 / 0x1EB06C). Opaque ones (DrawOpaqueObject) are drawn now
 * (d2s_draw_stage_object), so 2U's states around them apply as they are. */
void d2s_set_rs(uint32_t state, uint32_t v) { ecx = state; edx = v; PUSH32(esp, 0); sub_001DDEB0(); }
void d2s_set_stencil_enable(uint32_t on) { PUSH32(esp, on); PUSH32(esp, 0); sub_001DECE0(); }   /* stdcall */
void d2s_set_blend(uint32_t src, uint32_t dst)
{
    d2s_set_rs(0x40344, src); MEM32(D2S_VA(0x1EB068)) = src;
    d2s_set_rs(0x40348, dst); MEM32(D2S_VA(0x1EB06C)) = dst;
}

/* ── point sprites ─────────────────────────────────────────────────────
 * DOA2U's particles drawn as DrawVerticesUP(POINTLIST, XYZ|DIFFUSE, 16
 * bytes), the sprite on texture stage 3, through DOA3's own calls set up as
 * its embers are (0xF8970): world transform (6), vertex shader 0x42, blend
 * on, z writes off, stage 3 SELECTARG1 / MODULATE, light 0 off, then the
 * point states in DOA3's deferred cache (0x1EB118 size, 0x1EB11C min,
 * 0x1EB120 sprites, 0x1EB124 scale, 0x1EB128-0x1EB130 A B C, 0x1EB134 max;
 * DOA2U's 0x355430-0x35544C) and their dirty bits (0x1EAD68). The calls:
 * SetTransform 0x1DC3F0, SetTexture 0x1DD670, SetVertexShader 0x1E0310,
 * SetTextureState_TexCoordIndex 0x1DE5E0, LightEnable 0x1DD580,
 * DrawVerticesUP 0x1DF490 (stdcall), 0x17D530 (its state update). */
static void d3_set_texture(uint32_t stage, uint32_t tex) { PUSH32(esp, tex); PUSH32(esp, stage); PUSH32(esp, 0); sub_001DD670(); }
static void d3_light(uint32_t i, uint32_t on) { PUSH32(esp, on); PUSH32(esp, i); PUSH32(esp, 0); sub_001DD580(); }
void d2s_points_begin(const D2SPoints *p)
{
    uint32_t m = d2s_scratch + 0xF00u;   /* the world (DOA3's 0x5964B0, the identity) */
    memcpy((void *)XBOX_PTR(m), (const void *)XBOX_PTR(A_WORLD), 64);
    PUSH32(esp, m); PUSH32(esp, 6); PUSH32(esp, 0); sub_001DC3F0();
    d3_set_texture(0, 0);
    PUSH32(esp, 0x42); PUSH32(esp, 0); sub_001E0310();
    d2s_set_rs(0x40344, p->src); MEM32(D2S_VA(0x1EB068)) = p->src;
    d2s_set_rs(0x40348, p->dst); MEM32(D2S_VA(0x1EB06C)) = p->dst;
    d2s_set_rs(0x40304, 1);
    MEM32(D2S_VA(0x1EAD68)) |= 0x3200u; MEM32(D2S_VA(0x1EB05C)) = 1; MEM32(D2S_VA(0x1EB0E0)) = 0; MEM32(D2S_VA(0x1EB0B8)) = 0;
    d2s_set_rs(0x4035C, 0);
    MEM32(D2S_VA(0x1EAD68)) |= 0xC00u; MEM32(D2S_VA(0x1EB070)) = 0;
    MEM32(D2S_VA(0x1EAF20)) = 2; MEM32(D2S_VA(0x1EAF28)) = p->tex_colour ? 2u : 0u; MEM32(D2S_VA(0x1EAF30)) = 4;
    MEM32(D2S_VA(0x1EAF38)) = 2; MEM32(D2S_VA(0x1EAF3C)) = 0; MEM32(D2S_VA(0x1EAF44)) = 0;
    PUSH32(esp, 0); PUSH32(esp, 3); PUSH32(esp, 0); sub_001DE5E0();
    PUSH32(esp, 0); sub_0017D530();
    d3_light(0, 0);
    MEM32(D2S_VA(0x1EAD68)) |= 0x900u;
    MEM32(D2S_VA(0x1EB120)) = 1; MEM32(D2S_VA(0x1EB124)) = 1;
    MEMF(D2S_VA(0x1EB118)) = p->size; MEMF(D2S_VA(0x1EB11C)) = p->min; MEMF(D2S_VA(0x1EB134)) = p->max;
    MEMF(D2S_VA(0x1EB128)) = p->a; MEMF(D2S_VA(0x1EB12C)) = p->b; MEMF(D2S_VA(0x1EB130)) = p->c;
}
void d2s_points_draw(uint32_t tex, uint32_t data, uint32_t n)
{
    if (!n || !data) return;
    d3_set_texture(3, tex);
    MEM32(D2S_VA(0x1EAD68)) |= 0x900u;
    PUSH32(esp, 0x10); PUSH32(esp, data); PUSH32(esp, n); PUSH32(esp, 1); PUSH32(esp, 0); sub_001DF490();
}
void d2s_points_size(float size) { MEMF(D2S_VA(0x1EB118)) = size; MEM32(D2S_VA(0x1EAD68)) |= 0x900u; }
void d2s_points_end(void)
{
    MEM32(D2S_VA(0x1EB120)) = 0; MEM32(D2S_VA(0x1EAD68)) |= 0x900u; MEM32(D2S_VA(0x1EB124)) = 0;
    d3_set_texture(3, 0);
    MEM32(D2S_VA(0x1EAD68)) |= 0x800u; MEM32(D2S_VA(0x1EAF20)) = 1; MEM32(D2S_VA(0x1EAF30)) = 1;
    d3_light(0, 1);
    d2s_set_rs(0x4035C, 1); MEM32(D2S_VA(0x1EB070)) = 1;
    d2s_set_rs(0x40304, 0); MEM32(D2S_VA(0x1EB05C)) = 0;
    d2s_set_blend(0x302, 0x303);
    MEM32(D2S_VA(0x1EAD68)) |= 0x3200u; MEM32(D2S_VA(0x1EB0E0)) = 1; MEM32(D2S_VA(0x1EB0B8)) = 1;
}
/* DOA2U's point scale: (0.62 / fov) by the screen's lines over 720 (1 at
 * DOA2U's 720-line mode); DOA3's fov is 0x598B1C */
float d2s_point_scale(void)
{
    float fov = MEMF(D2S_VA(0x598B1Cu));
    return fov > 0.01f ? 0.62f / fov : 1.0f;
}

/* ── 2U's work matrix, host side ──────────────────────────────────────── */
D2SMat d2s_w, d2s_world;
static unsigned s_mat_next;   /* next scratch matrix this frame */
void d2s_m_copy_from_guest(D2SMat *d, uint32_t a) { memcpy(d->m, (const void *)XBOX_PTR(a), 64); }
void d2s_w_translate(float x, float y, float z)
{
    int k;
    for (k = 0; k < 4; k++) d2s_w.m[12 + k] += x * d2s_w.m[k] + y * d2s_w.m[4 + k] + z * d2s_w.m[8 + k];
}
void d2s_sincos16(uint32_t a, float *s, float *c)
{
    double r = (double)(a & 0xFFFFu) * (6.283185307179586 / 65536.0);
    *s = (float)sin(r); *c = (float)cos(r);
}
/* rows i, j: i' = c*i + s*j, j' = c*j - s*i */
static void w_rot_rows(int i, int j, uint32_t a)
{
    float s, c; int k;
    d2s_sincos16(a, &s, &c);
    for (k = 0; k < 4; k++) {
        float ri = d2s_w.m[i * 4 + k], rj = d2s_w.m[j * 4 + k];
        d2s_w.m[i * 4 + k] = c * ri + s * rj;
        d2s_w.m[j * 4 + k] = c * rj - s * ri;
    }
}
void d2s_w_rot_x(uint32_t a) { w_rot_rows(1, 2, a); }
void d2s_w_rot_y(uint32_t a) { w_rot_rows(2, 0, a); }
void d2s_w_rot_z(uint32_t a) { w_rot_rows(0, 1, a); }
void d2s_w_scale(float s)
{
    int k;
    for (k = 0; k < 12; k++) d2s_w.m[k] *= s;
}
/* ScaleWorkMatrix(x, y, z): on the object's own axes (its rows) */
void d2s_w_scale3(float x, float y, float z)
{
    int k;
    for (k = 0; k < 4; k++) { d2s_w.m[k] *= x; d2s_w.m[4 + k] *= y; d2s_w.m[8 + k] *= z; }
}
/* The work matrix into DOA3's TempMatrix (through a scratch copy, as
 * SetTempMatrix takes a pointer). */
void d2s_w_apply(void)
{
    uint32_t a = d2s_scratch + (s_mat_next++ & 31u) * 64u;
    memcpy((void *)XBOX_PTR(a), d2s_w.m, 64);
    d2s_set_matrix(a);
}
void d2s_to_world(const D2SMat *m, const float *v, float *o)
{
    int k;
    for (k = 0; k < 3; k++) o[k] = v[0] * m->m[k] + v[1] * m->m[4 + k] + v[2] * m->m[8 + k] + m->m[12 + k];
}
/* draw helpers: 2U's DrawOpaqueObject / DrawObjectEx onto DOA3's */
uint32_t d2s_objs, d2s_texs;
uint32_t d2s_tex_at(uint32_t i) { return d2s_texs && i < 400u ? MEM32(d2s_texs + i * 4u) : 0u; }
uint32_t d2s_obj_at(uint32_t id) { return d2s_objs && id < 0x280u ? MEM32(d2s_objs + id * 4u) : 0u; }

/* 2026-12-20: DOA2U's effect objects. DOA2U loads efc0.xpr at boot
 * (RegisterTecmoXPR) into g_EFCModelDefinitionObjects 0xEB31A0, one pointer
 * an object in the xpr's order (Aerial Gardens' mist sprite 0xEB32E4 is
 * object 81). DOA3 has no such bank, and its RegisterXprResources 0x86F90
 * fills fixed tables only (kind 0 a fighter slot, 1 a stage slot, 2 its own
 * common bank), so the file, converted as a stage xpr (doa2u_efc_xpr), is
 * registered here the same way into tables of its own: each resource
 * through D3DResource_Register 0x1E0900, then 0x87100's object fix-up (the
 * vertex buffers in order, an index buffer header a stream with indices,
 * XGSetIndexBufferHeader 0x1F1200) and 0x87310's (a material's texture
 * index to its texture, 0x888 none). The objects are marked stage objects
 * (+4 kind 1, +8 slot 0): DOA3's draw (0x17DF00) only culls a kind-1
 * object's materials by their spheres (0x17D7B0) and copies kind and slot
 * into its queued commands. Loaded on first use. */
#define EFC_MAX_OBJ 256u
static uint32_t s_efc_objs;   /* guest: the object pointers */
static uint32_t s_efc_n;
static int s_efc_state;       /* 0 not tried, 1 loaded, -1 none */
static int efc_load(void)
{
    const uint8_t *cv;
    uint32_t n, base, dbase, q, i, k, nvb = 0, ntex = 0, nib = 0, vb_tab = 0, tex_tab = 0, ib_tab = 0, vi = 0;
    uint32_t sv[6] = { eax, ebx, ecx, edx, esi, edi };
    s_efc_state = -1;
    if (!(cv = doa2u_efc_xpr(&n)) || n < 0x30 || !(base = xbox_HeapAllocHigh(n, 0x1000))) return 0;
    memcpy((void *)XBOX_PTR(base), cv, n);
    dbase = base + MEM32(base + 8u);
    s_efc_n = MEM32(base + 0x18u);
    if (!s_efc_n || s_efc_n > EFC_MAX_OBJ) return 0;
    /* the resource list: counted, then registered (0x86F90's walk) */
    for (q = base + 0xCu, i = 0; i < 0x1000u; i++) {
        uint32_t c = MEM32(q);
        if (c == 0x80000000u) { q += 8u + MEM32(q + 4u); continue; }
        if (!(c & 0x70000u)) { nvb++; q += 12u; }
        else if ((c & 0x70000u) == 0x40000u) { ntex++; q += 20u; }
        else break;
    }
    if (!(vb_tab = xbox_HeapAllocHigh((nvb + 1u) * 4u, 16)) || !(tex_tab = xbox_HeapAllocHigh((ntex + 1u) * 4u, 16)) ||
        !(ib_tab = xbox_HeapAllocHigh(s_efc_n * 4u * 12u, 16)) || !(s_efc_objs = xbox_HeapAllocHigh(s_efc_n * 4u, 16))) return 0;
    nvb = ntex = 0;
    for (q = base + 0xCu, i = 0; i < 0x1000u; i++) {
        uint32_t c = MEM32(q), t = c & 0x70000u;
        if (c == 0x80000000u) { q += 8u + MEM32(q + 4u); continue; }
        if (t && t != 0x40000u) break;
        if (!t) MEM32(vb_tab + nvb++ * 4u) = q; else MEM32(tex_tab + ntex++ * 4u) = q;
        PUSH32(esp, dbase); PUSH32(esp, q); PUSH32(esp, 0); sub_001E0900();   /* D3DResource_Register(resource, data) */
        q += t ? 20u : 12u;
    }
    for (i = 0; i < s_efc_n; i++) {
        uint32_t o = base + MEM32(base + 0x28u + i * 4u), m;
        MEM32(o + 4u) = 1u; MEM32(o + 8u) = 0; MEM32(o + 0xCu) = 0;
        for (k = 0; k < 4u; k++)   /* streams {nv, vb, ni, ib} at +0x10 */
            if (MEM32(o + 0x10u + k * 16u)) MEM32(o + 0x14u + k * 16u) = vi < nvb ? MEM32(vb_tab + vi++ * 4u) : 0;
        for (k = 0; k < 4u; k++)
            if (MEM32(o + 0x18u + k * 16u)) {
                uint32_t hdr = ib_tab + nib++ * 12u, data = MEM32(o + 0x1Cu + k * 16u) + base;
                MEM32(o + 0x1Cu + k * 16u) = hdr;
                PUSH32(esp, data); PUSH32(esp, hdr); PUSH32(esp, 0); PUSH32(esp, 0x65); PUSH32(esp, 0); PUSH32(esp, 0);
                PUSH32(esp, 0); sub_001F1200();   /* XGSetIndexBufferHeader */
            }
        for (m = o + 0x60u; MEM32(m); m += MEM32(m + 4u) * 4u) {
            uint32_t p = m + 0x6Cu, c = MEM32(m + 0x68u);
            for (; c; c--, p += 16u) {
                uint32_t t = MEM32(p);
                MEM32(p) = t == 0x888u || t >= ntex ? 0 : MEM32(tex_tab + t * 4u);
            }
        }
        MEM32(s_efc_objs + i * 4u) = o;
    }
    eax = sv[0]; ebx = sv[1]; ecx = sv[2]; edx = sv[3]; esi = sv[4]; edi = sv[5];
    s_efc_state = 1;
    fprintf(stderr, "[D2S] efc0.xpr: %u objects, %u vertex buffers, %u textures, %u index buffers at 0x%08X\n", s_efc_n, nvb, ntex, nib, base);
    fflush(stderr);
    return 1;
}
uint32_t d2s_efc_obj(unsigned k)
{
    if (!s_efc_state) efc_load();
    return s_efc_state > 0 && k < s_efc_n ? MEM32(s_efc_objs + k * 4u) : 0;
}
/* 0x17DF00 (thiscall, ECX the object, float alpha, ret 4): every material
 * of the object drawn there and then, blending on where it needs it: what
 * DOA3's stages draw with in their flush hooks (0xEAF70 -> 0xE5090), and
 * DOA2U's DrawObjectEx 0x700 (row 7 of 0x7B0288). */
/* 2026-12-20: added glows ahead of the fighters' blended parts. DOA3 draws
 * the fighters through 0x17D900 too; their blended materials (hair) go to
 * the depth-sorted list, which the flush (0x180510) runs after hook 0
 * (0xC58A88), the stage list (0xC58A90) and hook 1 (0xC58A8C). A DOA2U
 * glow drawn there under SRCALPHA / ONE with its material's depth writes
 * on (CullType bit 3 clear: DOA2U draws its list 1 after its fighters')
 * hid the hair behind it: "bald" fighters (Koku An's halos 2026-12-10;
 * its floor light 0x1F6 is marked too). An added draw needs no depth (the order of
 * added draws does not change the sum), so a blended material drawn added
 * there writes none, as DOA3 marks its own glows (material +8 high half
 * 2, read by 0x17DF00 and 0x180730). Hooks 2-5 and the last list run after
 * the sorted list and keep DOA2U's states. */
#define MAT_FIRST(o) ((o) + 0x60u)
#define MAT_NEXT(m)  ((m) + MEM32((m) + 4u) * 4u)
static int s_xfx_cur = -1;
static void draw_now_obj(uint32_t o, float a);
static int added_before_hair(void) { return MEM32(D2S_VA(0x1EB06C)) == 1u && s_xfx_cur <= 1; }   /* DESTBLEND ONE; no hook, 0 or 1 */
static void added_log(uint32_t o)   /* the object's address (each once) */
{
    static uint32_t s_seen[64]; static unsigned s_n;
    unsigned i;
    for (i = 0; i < s_n; i++) if (s_seen[i] == o) return;
    if (s_n < 64) s_seen[s_n++] = o;
    for (i = 0; i < 0x280u && d2s_objs; i++) if (d2s_obj_at(i) == o) break;
    fprintf(stderr, "[D2S] added object 0x%X (%08X) drawn ahead of the fighters' blended parts: no depth writes\n",
            i < 0x280u ? i : 0xFFFFu, o);
    fflush(stderr);
}
/* queued (0x17D900: alpha words 1-3 to the lists, read when they run): the
 * blended materials keep the mark until the flush is over (added_unmark,
 * from d2s_late). 2026-12-23: it was never undone, so an object kept it for
 * the rest of its load, however it was drawn next, and the shared effect
 * objects (DOA3's common bank, efc0.xpr's) kept it for every later stage */
static struct { uint32_t m, w; unsigned slot, epoch; } s_marks[1024];
static unsigned s_nmarks;
static void added_unmark(void)
{
    while (s_nmarks) {
        uint32_t m = s_marks[--s_nmarks].m, w = s_marks[s_nmarks].w;
        if (s_marks[s_nmarks].epoch == d2s_slot_epoch(s_marks[s_nmarks].slot) &&
            MEM32(m + 8u) == (w | 0x20000u)) MEM32(m + 8u) = w;
    }
}
static void added_mark_queued(uint32_t o)
{
    uint32_t m;
    unsigned slot = MEM8(A_STAGE_BANK_INDEX) & 1u, ep = d2s_slot_epoch(slot);
    int n = 0;
    if (!o || !added_before_hair()) return;
    for (m = MAT_FIRST(o); MEM32(m) != 0 && MEM32(m + 4u) && n < 64; m = MAT_NEXT(m), n++) {
        uint32_t w = MEM32(m + 8u);
        if ((w & 0xFFFFu) && !(w >> 16) && s_nmarks < sizeof s_marks / sizeof s_marks[0]) {
            s_marks[s_nmarks].m = m; s_marks[s_nmarks].w = w;
            s_marks[s_nmarks].slot = slot; s_marks[s_nmarks].epoch = ep;
            s_nmarks++;
            MEM32(m + 8u) = w | 0x20000u; added_log(o);
        }
    }
}
void d2s_draw_now(uint32_t id, float a) { draw_now_obj(d2s_obj_at(id), a); }
static void draw_now_obj(uint32_t o, float a)
{
    uint32_t m, saved[64];
    int n = 0, i, patch;
    if (!o || !(a > 0.0f)) return;
    /* there and then (0x17DF00 blends a material of alpha word != 0, or
     * all of them at a < 1): the mark only for this draw */
    patch = added_before_hair();
    if (patch) for (m = MAT_FIRST(o); MEM32(m) != 0 && MEM32(m + 4u) && n < 64; m = MAT_NEXT(m)) {
        uint32_t w = saved[n++] = MEM32(m + 8u);
        if (((w & 0xFFFFu) || a < 1.0f) && !(w >> 16)) { MEM32(m + 8u) = w | 0x20000u; added_log(o); }
    }
    d2s_w_apply();
    ecx = o;
    PUSH32(esp, f2u(a > 1.0f ? 1.0f : a)); PUSH32(esp, 0); sub_0017DF00();
    if (patch) for (m = MAT_FIRST(o), i = 0; i < n; m = MAT_NEXT(m), i++) MEM32(m + 8u) = saved[i];
}
/* inside an extra-effect slot (d2s_extra_effect), as a DOA3 stage's hook
 * draws: there and then only. Queueing from a hook (0x17D900 / 0x17DD20)
 * while the flush runs puts a part in a list the flush may already have
 * walked (the sorted one, alpha word 2; the last one, from extra effect 5),
 * and it would not be drawn; DOA3's own hook functions never queue. (A
 * hang in the flush's stage-list walk, Koku An 2026-12-10, was the mirror
 * pass's: d2s_mirror_fighters.) */
#define A_LAST_LIST     D2S_VA(0xAD8A78u)
#define A_LAST_LIST_END D2S_VA(0xB58A78u)   /* where DrawStageObject 0x17DD20 appends */
static int last_list_ours(void)   /* not redirected by a stage's own list */
{
    uint32_t e = MEM32(A_LAST_LIST_END);
    return e >= A_LAST_LIST && e < A_LAST_LIST_END;
}
void d2s_draw_opaque(uint32_t id)
{
    if (s_xfx_cur >= 0 && last_list_ours()) { d2s_draw_now(id, 1.0f); return; }
    d2s_w_apply();
    if (d2s_dbg() & D2S_DBG_HALFA) d2s_draw_object(d2s_obj_at(id), 0.5f);
    else d2s_draw_stage_object(d2s_obj_at(id));
}
void d2s_draw_alpha(uint32_t id, float a)
{
    if (!(a > 0.0f)) return;
    if (s_xfx_cur >= 0 && last_list_ours()) { d2s_draw_now(id, a); return; }   /* in a slot */
    d2s_w_apply(); d2s_draw_object(d2s_obj_at(id), a);
}
/* 2026-12-23: DrawObjectEx 0x288E40 with its routing flags. DOA2U's row
 * (flags >> 8 & 7 of the table 0x7B0288) says when a see-through part is
 * drawn against the fighters' hair, which is in the depth-sorted list of
 * both games and writes depth on its near-invisible edges too: a part drawn
 * after it is refused there and leaves the hair's outline without the part
 * (Aquarium's water and glass, 2026-12-23).
 *   7 (0x700)  every material there and then     -> 0x17DF00, d2s_draw_now
 *   1 (0x100)  every material to list 1, before the sorted list
 *                                                -> DOA3's stage list 0xC58A90
 *   4 (0x400)  every material to list 4, after it -> the last list 0xAD8A78
 * The stage list is filled as 0x17DD20 fills the last one, its end pointer
 * turned to the stage list's for the call; its alpha word 2 (sorted, even in
 * 0x17DD20) reads 1 for it. In a slot everything is there and then; into a
 * list of the stage's own (d2s_fx_list_begin, a mirror pass) all goes to it.
 * A port that runs one of DOA2U's slots inside its draw says so with
 * d2s_draw_slot(n) (-1 the stage's own part again; the core puts it back):
 * slots 0 and 1 come before the hair, 2-5 after it, whatever the flags. */
static int s_draw_slot = -1;
void d2s_draw_slot(int slot) { s_draw_slot = slot; }
static int obj_blended(uint32_t o)   /* a material that is not drawn there and then */
{
    uint32_t m;
    int n = 0;
    for (m = MAT_FIRST(o); MEM32(m) != 0 && MEM32(m + 4u) && n < 64; m = MAT_NEXT(m), n++) if (MEM16(m + 8u)) return 1;
    return 0;
}
#define A_STAGE_LIST     D2S_VA(0xB58A88u)
#define A_STAGE_LIST_END D2S_VA(0xC58A90u)   /* the list ends below 0xC58A88 */
static void draw_first(uint32_t o, float a)
{
    uint32_t m, end = MEM32(A_STAGE_LIST_END), last = MEM32(A_LAST_LIST_END), changed[64];
    int n = 0, i;
    if (end < A_STAGE_LIST || end + 0x2000u > D2S_VA(0xC58A88u)) { draw_now_obj(o, a); return; }   /* no room */
    added_mark_queued(o);
    for (m = MAT_FIRST(o); MEM32(m) != 0 && MEM32(m + 4u) && n < 64; m = MAT_NEXT(m))
        if (MEM16(m + 8u) == 2u) { MEM16(m + 8u) = 1u; changed[n++] = m; }
    d2s_w_apply();
    MEM32(A_LAST_LIST_END) = end;
    d2s_draw_object(o, a);
    MEM32(A_STAGE_LIST_END) = MEM32(A_LAST_LIST_END);
    MEM32(A_LAST_LIST_END) = last;
    for (i = 0; i < n; i++) MEM16(changed[i] + 8u) = 2u;
}
static void draw_last(uint32_t o, float a) { d2s_w_apply(); d2s_draw_object(o, a); }
void d2s_draw_ex_obj(uint32_t o, uint32_t flags, float a)
{
    uint32_t row = flags >> 8 & 7u;
    if (!o || !(a > 0.0f)) return;
    if (a > 1.0f) a = 1.0f;
    if (!last_list_ours() || (d2s_dbg() & D2S_DBG_LATE)) {
        if (row == 7u && a >= 1.0f && !(MEM32(D2S_VA(0x1EB06C)) == 1u)) { d2s_w_apply(); d2s_draw_stage_object(o); }
        else draw_last(o, a);
    } else if (s_xfx_cur >= 0) draw_now_obj(o, a);
    else if (s_draw_slot >= 0 && row == 7u && a >= 1.0f && MEM32(D2S_VA(0x1EB06C)) != 1u && (s_draw_slot < 2 || !obj_blended(o))) {
        d2s_w_apply(); d2s_draw_stage_object(o);   /* a full part, not additive: with the stage (its own materials' lists) */
    }
    else if (s_draw_slot >= 2 || row == 4u) draw_last(o, a);
    else if (s_draw_slot >= 0 || row == 1u) draw_first(o, a);
    else if (row == 7u) draw_now_obj(o, a);
    else draw_last(o, a);
}
void d2s_draw_ex(uint32_t id, uint32_t flags, float a) { d2s_draw_ex_obj(d2s_obj_at(id), flags, a); }
/* rollback.489: a stage whose own code is not ported yet: every object of
 * its converted xpr drawn in place, opaque (the guide's converter check,
 * section 7). The count is the drawn slot's own file's (+0x18). */
void d2s_draw_fallback(void)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), xpr = MEM32(A_SLOT_FILES + slot * 12u), n, i;
    if (!xpr || memcmp((const void *)XBOX_PTR(xpr), "XPR0", 4) != 0) return;
    n = MEM32(xpr + 0x18u);
    if (n > 640u) n = 640u;
    d2s_camera_update();
    d2s_push_matrix();
    d2s_m_copy_from_guest(&d2s_world, A_WORLD_MATRIX);
    d2s_w = d2s_world;
    d2s_w_translate(0.0f, 1.0f, 0.0f);
    for (i = 0; i < n; i++) if (d2s_obj_at(i)) d2s_draw_opaque(i);
    d2s_pop_matrix();
}

/* ── the camera ───────────────────────────────────────────────────────── */
/* 2U reads the camera's eye (BakEyeVector), its yaw / pitch and the near
 * plane. DOA3 keeps them where its camera setter (0x29E30) puts them for
 * the frame, whatever camera mode is running: the eye (0x59C5B4, 0x5A27BC,
 * 0x596AD8), the target (0x5A26C4, 0x591F58, 0x5964F4), the view and
 * projection it hands D3D (0x598B30, 0x5A2680; its world, 0x5964B0, is
 * the identity) and cos(fov / 2) (0x596A4C, 2U's 0x87D228). */
#define A_EYE_X   D2S_VA(0x59C5B4u)
#define A_EYE_Y   D2S_VA(0x5A27BCu)
#define A_EYE_Z   D2S_VA(0x596AD8u)
#define A_TGT_X   D2S_VA(0x5A26C4u)
#define A_TGT_Y   D2S_VA(0x591F58u)
#define A_TGT_Z   D2S_VA(0x5964F4u)
#define A_VIEW    D2S_VA(0x598B30u)
#define A_PROJ    D2S_VA(0x5A2680u)
#define A_COS_HALF_FOV D2S_VA(0x596A4Cu)
float d2s_eye[3], d2s_target[3];
uint32_t d2s_yaw, d2s_pitch, d2s_roll;
/* 2026-12-12: DOA2U's full-screen flash quads (BuildCameraFacingQuadMatrix
 * 0x14A8A0 callers: Burai Zenin's lightning flash, Miyama's sky flash) put
 * an object 0.301 before the eye, turned by the camera's yaw / pitch / roll,
 * by sin(fov / 2) * (75, 48 or 55): sized for DOA2U's 4:3 picture, near
 * plane and FOV. Under DOA3's camera (another FOV and near plane, 16:9, its
 * own roll) it left parts of the screen bare. This builds the same quad from
 * what DOA3 hands D3D: the view matrix's axes (so roll and all), at a depth
 * past DOA3's near plane, scaled so the object's own bounds (its stream's
 * positions, centred on the view axis) cover the frustum at that depth with a 1.25 margin. d2s_w is
 * set (DOA3's world is the identity); 0 if the object has no positions. */
int d2s_screen_quad(uint32_t obj)
{
    float lo[3] = { 1e30f, 1e30f, 1e30f }, hi[3] = { -1e30f, -1e30f, -1e30f }, half[2], mid[3];
    float ax[3][3], eye[3], zn, depth, sx, sy;
    unsigned k;
    int i, j, got = 0;
    for (k = 0; k < 2 && obj; k++) {   /* DOA2U streams 0 / 1: positions first */
        uint32_t vb = 0, nv = d2s_fx_stream_vb(obj, k, &vb), data, stride = k ? 0x18u : 0x20u, v;
        if (!nv || !vb || nv > 0x10000u) continue;
        data = MEM32(vb + 4u) & 0x03FFFFFFu;
        if (!data) continue;
        for (v = 0; v < nv; v++)
            for (j = 0; j < 3; j++) {
                float c = MEMF(data + v * stride + 4u * (uint32_t)j);
                if (c != c) continue;
                if (c < lo[j]) lo[j] = c;
                if (c > hi[j]) hi[j] = c;
                got = 1;
            }
        break;
    }
    for (j = 0; j < 3; j++) mid[j] = (lo[j] + hi[j]) * 0.5f;
    half[0] = (hi[0] - lo[0]) * 0.5f; half[1] = (hi[1] - lo[1]) * 0.5f;
    if (!got || !(half[0] > 1e-6f) || !(half[1] > 1e-6f) || d2s_proj[0] <= 0.0f || d2s_proj[5] <= 0.0f) {
        static uint32_t s_failed;
        if (s_failed != obj && doa3_log_enabled()) {
            uint32_t vb0 = 0, vb1 = 0, n0 = d2s_fx_stream_vb(obj, 0, &vb0), n1 = d2s_fx_stream_vb(obj, 1, &vb1);
            s_failed = obj;
            fprintf(stderr, "[D2S] screen quad: object %08X refused: got %d, half %g x %g, P11 %g P22 %g; stream 0 %u verts vb %08X data %08X, stream 1 %u verts vb %08X\n",
                    obj, got, half[0], half[1], d2s_proj[0], d2s_proj[5], n0, vb0, vb0 ? MEM32(vb0 + 4u) : 0u, n1, vb1);
            fflush(stderr);
        }
        return 0;
    }
    for (i = 0; i < 3; i++) {   /* row-vector view: column i is camera axis i */
        float l = 0.0f;
        for (j = 0; j < 3; j++) { ax[i][j] = d2s_view[j * 4 + i]; l += ax[i][j] * ax[i][j]; }
        l = sqrtf(l);
        if (l < 1e-6f) return 0;
        for (j = 0; j < 3; j++) ax[i][j] /= l;
    }
    for (j = 0; j < 3; j++)    /* the eye: -(t.x * right + t.y * up + t.z * fwd) */
        eye[j] = -(d2s_view[12] * ax[0][j] + d2s_view[13] * ax[1][j] + d2s_view[14] * ax[2][j]);
    zn = d2s_proj[10] != 0.0f ? -d2s_proj[14] / d2s_proj[10] : 0.0f;
    depth = zn > 0.0f && zn < 10.0f ? zn * 2.0f : 0.301f;
    if (depth < 0.301f) depth = 0.301f;
    sx = depth / d2s_proj[0] * 1.25f / half[0];
    sy = depth / d2s_proj[5] * 1.25f / half[1];
    {
        static uint32_t s_logged;
        if (s_logged != obj && doa3_log_enabled()) {
            s_logged = obj;
            fprintf(stderr, "[D2S] screen quad: object %08X bounds x %.4f..%.4f y %.4f..%.4f z %.4f..%.4f, near %.4f, depth %.4f, P11 %.3f P22 %.3f\n",
                    obj, lo[0], hi[0], lo[1], hi[1], lo[2], hi[2], zn, depth, d2s_proj[0], d2s_proj[5]);
            fflush(stderr);
        }
    }
    /* the object's centre on the view axis, its plane (mid z) at depth */
    memset(&d2s_w, 0, sizeof d2s_w);
    for (j = 0; j < 3; j++) {
        d2s_w.m[j] = ax[0][j] * sx;
        d2s_w.m[4 + j] = ax[1][j] * sy;
        d2s_w.m[8 + j] = ax[2][j];
        d2s_w.m[12 + j] = eye[j] + ax[2][j] * (depth - mid[2]) - ax[0][j] * (mid[0] * sx) - ax[1][j] * (mid[1] * sy);
    }
    d2s_w.m[15] = 1.0f;
    return 1;
}
float d2s_near_r = 0.6f;     /* 2U: NearPlane / cos(fov / 2) + 0.1 */
float d2s_view[16], d2s_proj[16];
void d2s_camera_update(void)
{
    float t[3], d[3], len, c = u2f(MEM32(A_COS_HALF_FOV));
    d2s_eye[0] = u2f(MEM32(A_EYE_X)); d2s_eye[1] = u2f(MEM32(A_EYE_Y)); d2s_eye[2] = u2f(MEM32(A_EYE_Z));
    t[0] = u2f(MEM32(A_TGT_X)); t[1] = u2f(MEM32(A_TGT_Y)); t[2] = u2f(MEM32(A_TGT_Z));
    memcpy(d2s_target, t, 12);
    memcpy(d2s_view, (const void *)XBOX_PTR(A_VIEW), 64);
    memcpy(d2s_proj, (const void *)XBOX_PTR(A_PROJ), 64);
    /* the near plane: zn = -P43 / P33 */
    if (d2s_proj[10] != 0.0f && c > 0.05f) {
        float zn = -d2s_proj[14] / d2s_proj[10];
        if (zn > 0.0f && zn < 10.0f) d2s_near_r = zn / c + 0.1f;
    }
    /* yaw about Y from +Z, pitch positive looking down (2U's sense: the
     * river shows for pitches 0x301..0x4000) */
    d[0] = t[0] - d2s_eye[0]; d[1] = t[1] - d2s_eye[1]; d[2] = t[2] - d2s_eye[2];
    len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (len > 1e-4f) {
        double fy = -d[1] / len;
        d2s_yaw = (uint32_t)(int32_t)(atan2(d[0], d[2]) * (65536.0 / 6.283185307179586)) & 0xFFFFu;
        d2s_pitch = (uint32_t)(int32_t)(asin(fy < -1 ? -1 : fy > 1 ? 1 : fy) * (65536.0 / 6.283185307179586)) & 0xFFFFu;
    }
    {   /* rollback.487: the roll, the active camera's +0x34 (radians; DOA2U's
         * camera roll, which the scripted shots set in degrees) */
        int slot = (int8_t)MEM8(D2S_VA(0x4E023Eu));
        float r = slot >= 0 && slot < 8 ? MEMF(D2S_VA(0x4DAE90u) + 0xC80u * (uint32_t)slot + 0x34u) : 0.0f;
        d2s_roll = r == r && r > -100.0f && r < 100.0f ? (uint32_t)(int32_t)(r * (65536.0f / 6.2831853f)) & 0xFFFFu : 0u;
    }
}
/* Core::Graphics::TestSphereVisibility (2U 0x286880): the sphere (world
 * space) against the view frustum's sides and near plane. */
int d2s_sphere_visible(const float *w, float r)
{
    float v[3];
    int k;
    for (k = 0; k < 3; k++) v[k] = w[0] * d2s_view[k] + w[1] * d2s_view[4 + k] + w[2] * d2s_view[8 + k] + d2s_view[12 + k];
    if (v[2] + r <= 0.0f) return 0;
    if (fabsf(v[0]) * d2s_proj[0] - v[2] > r * sqrtf(1.0f + d2s_proj[0] * d2s_proj[0])) return 0;
    if (fabsf(v[1]) * d2s_proj[5] - v[2] > r * sqrtf(1.0f + d2s_proj[5] * d2s_proj[5])) return 0;
    return 1;
}

/* ── DOA2U's occlusion fades ──────────────────────────────────────────── */
/* A dat occluder: {.., +8 vertices, +0xC triangles, +0x10 centre, +0x1C
 * radius} in stage space. */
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
static int occ_hit(uint32_t occ, const D2SMat *m, const float *p0, const float *p1, float r)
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
            d2s_to_world(m, v, t[k]);
        }
        if (p1 ? seg_tri(p0, p1, t[0], t[1], t[2]) : pt_tri2(p0, t[0], t[1], t[2]) < r * r) return 1;
    }
    return 0;
}
static int occluder_clear(uint32_t occ, const D2SMat *m, const float fp[2][3], const int *use, int near_test)
{
    float c[3], cl[3], r = u2f(MEM32(occ + 0x1C));
    int p;
    memcpy(cl, (const void *)XBOX_PTR(occ + 0x10), 12);
    d2s_to_world(m, cl, c);
    for (p = 0; p < 2; p++) {
        /* 0x14B4D0's sphere checks: off the line, or beyond the fighter */
        float d[3], e[3], dd, t, q[3];
        if (use && !use[p]) continue;
        sub3(fp[p], d2s_eye, d); sub3(c, d2s_eye, e);
        dd = dot3(d, d);
        t = dd > 0.0f ? dot3(e, d) / dd : 0.0f;
        q[0] = d2s_eye[0] + d[0] * t; q[1] = d2s_eye[1] + d[1] * t; q[2] = d2s_eye[2] + d[2] * t;
        if (dist3(q, c) > r) continue;
        if (dist3(d2s_eye, fp[p]) + r < dist3(d2s_eye, c)) continue;
        if (occ_hit(occ, m, d2s_eye, fp[p], 0.0f)) return 0;
    }
    /* 0x14B5E0: the near plane inside it */
    if (near_test && dist3(c, d2s_eye) <= d2s_near_r + r && occ_hit(occ, m, d2s_eye, NULL, d2s_near_r)) return 0;
    return 1;
}
int d2s_occluder_clear(uint32_t occ, const D2SMat *m, const float fp[2][3], const int *use) { return occluder_clear(occ, m, fp, use, 1); }
/* rollback.487: 0x14B4D0 alone (the effect engines test the near plane apart) */
int d2s_occluder_clear_fighters(uint32_t occ, const D2SMat *m, const float fp[2][3], const int *use) { return occluder_clear(occ, m, fp, use, 0); }

/* ── the fighters ─────────────────────────────────────────────────────── */
/* DOA3's bones are the skeleton matrices its shadow pass reads (0x51330):
 * 0x590850 + 0x5C0 a fighter, 0x40 a bone, the position in the last row; a
 * fighter is shown while byte +0x52 of its Player record is set. */
#define A_SKELETONS D2S_VA(0x590850u)
#define SKEL_STRIDE 0x5C0u
int d2s_fighter_shown(int f) { return (unsigned)f < 2u && MEM8(D2S_PLAYERS + (uint32_t)f * 0x68u + 0x52u) != 0; }
void d2s_bone_pos(int f, int b, float *o)
{
    if ((unsigned)f >= 2u || (unsigned)b >= 23u) { o[0] = o[1] = o[2] = 0.0f; return; }
    memcpy(o, (const void *)XBOX_PTR(A_SKELETONS + (uint32_t)f * SKEL_STRIDE + (uint32_t)b * 0x40u + 0x30u), 12);
}
/* Battle::Stages::Ground::SampleHeight: DOA3's 0xDBE20 (cdecl x, z; ST0) */
float d2s_ground_height(float x, float z)
{
    float h;
    PUSH32(esp, f2u(z)); PUSH32(esp, f2u(x));
    PUSH32(esp, 0); sub_000DBE20();
    h = (float)g_fp_stack[g_fp_top & 7]; g_fp_top++;
    esp += 8;
    return h;
}

/* ── sounds ───────────────────────────────────────────────────────────────
 * DOA2U's stage sounds, ported. The waves are DOA2U's own: a stage's bank
 * (doa2u_stage.c) is its env_XX.wva and the footstep waves of game_se.wva,
 * loaded by DOA3 into a stage SE slot (key 0x4000) like any env_*.wva
 * (g_stage_envs, d2s_load_file).
 *
 * Ambience and the stages' one-shots: DOA2U's stage SE records, read from
 * DOA2.xbe. Per stage, 0x7AD248 + stage * 12 {enabled (-1 off), record
 * range, emitter range}; records 0x7AD138[a] .. 0x7AD13C[a] - 1 (scripts
 * 0x79A658[i]), emitters 0x7AD1C0[b] .. 0x7AD1C4[b] - 1 (0x48 bytes at
 * 0x79AED0 + i * 0x48). InitStageSERecords (0x26A840, from StageWorkReset
 * through 0x26B040) resets them; UpdateStageSERecords (0x26AA10) runs each
 * record's script (RunStageSERecordScript 0x269EC0, handlers 0x7AD5A0) and
 * steps each emitter's fade and distance attenuation, once a frame when not
 * paused. Yozakura (0x30): records 247-248, emitters 472-474.
 *   record 247: if (surround + Dolby Digital) { 472 fade in, play if not
 *     playing; 473 volume -88, fade in, play } else { the same with 473 at
 *     -80 }: two stereo loops, 0x4000 (the stage) and 0x4001 (the river,
 *     quieter with the camera's distance from 473). The port is stereo.
 *   record 248: halt; select 474; play; restart: 0x4002 once each time
 *     Yozakura_PlayWallSplatSE (0x1E6DA0) triggers it, at the fighter.
 * Here the records run on the stage's live frames (the draw hook), reset on
 * the first live frame after SetupFloorAndWalls; the splat trigger is
 * DOA3's own for its stages' splat sounds (0x107A90, 0x15EA20): a fighter
 * shown whose Player +0x40 (the wall splat state) turns 1, unless SEs are
 * off (0x596AA5). DOA2U's trigger, GroundSlamType 3, comes from an AnimDef
 * opcode (0x73) DOA3's motions do not have.
 * DOA2U quirk not kept: until the splat record has run once its emitter is
 * the record's index (InitStageSERecords gives record k emitter k), so on
 * Yozakura the first splat moves the river's emitter; here the position
 * goes to the record's own emitter.
 *
 * Footsteps: d2s_footstep (PlayFootstepSE 0x99B30). */
#define X_SE_STAGE_ROWS   0x7AD248u
#define X_SE_REC_FIRST    0x7AD138u
#define X_SE_EM_FIRST     0x7AD1C0u
#define X_SE_SCRIPTS      0x79A658u
#define X_SE_EMITTERS     0x79AED0u
/* rollback.486: sized for the worst stage the port docs list (Shrine: 59
 * records, 178 emitters; Burai Zenin 15 / 127) */
#define SE_RECS           64
#define SE_EMS            192
#define SE_SCRIPT_DW      256
#define SE_USE_VAR        0x7FFFFFFF   /* an argument that means the record's variable */
#define A_SE_OFF          D2S_VA(0x596AA5u)    /* SEs suppressed (replays) */
#define A_CHANNELS        D2S_VA(0x7FD3C8u)    /* DOA3's 40 SE channels, 0x60 bytes */
#define CHANNELS          40u
#define A_BANK_KEYS       D2S_VA(0x7FE2D4u)    /* the 7 bank slots' keys */
#define A_BANK_DATA       D2S_VA(0x2D3E7Cu)    /* the 7 bank slots' data */
#define A_SE_MASTER       D2S_VA(0x2D3EA0u)    /* int, 100: the master for ids >= 0x3000 */
#define A_3D_MIN_DIST     D2S_VA(0x946300u)    /* float: the next 3D SE's min distance (DOA3 resets it to 12) */
#define A_MENU_STATE      D2S_VA(0x5A262Au)
#define A_SCENE           D2S_VA(0x598E80u)

typedef struct {
    float pos[4];        /* +0x00 */
    float wpos[4];       /* +0x10: where the voice plays (from pos each frame it plays) */
    uint32_t se;         /* +0x20 */
    int base;            /* +0x24: -100..0 */
    float min, max, rolloff;   /* +0x28.. attenuation by the camera's distance */
    uint8_t atten, view; /* +0x34, +0x35 (view: pos in view space) */
    uint8_t off;         /* not the stage bank's (DOA2U's game_se ids): never played */
    int fade;            /* +0x36: > 0 fading to target, < 0 the same counted up */
    float target, cur;   /* +0x40, +0x44 */
    int stop_in;         /* rollback.487: d2s_se_fade_stop's frames left, 0 none */
} SeEm;
typedef struct {
    int em;              /* +0x00: the selected emitter (local index) */
    int pc;              /* +0x04: dword index into the script, -1 none */
    int var;             /* +0x0C */
    int wait;            /* +0x10 (short) */
    int stopped;         /* +0x12 (short) */
    uint8_t skip, cond;  /* +0x14, +0x15 */
} SeRec;
typedef struct {
    int ok;
    uint32_t r0, e0;     /* DOA2U's first record and emitter */
    int nrec, nem;
    uint32_t script[SE_RECS][SE_SCRIPT_DW];
    SeEm em_def[SE_EMS], em[SE_EMS];
    SeRec rec[SE_RECS];
    int splat_rec, splat_em;   /* local indices; -1 none */
    uint32_t pos_buf;    /* guest: a vec4 per emitter, the 3D voices' positions */
    uint8_t splat_prev[2];
} SeStage;
static SeStage s_ses[D2S_COUNT];
static SeStage *s_se = &s_ses[0];   /* the current stage's */
/* the first emitter record k's script selects (ops 9 / 10), -1 none */
static int se_rec_em(const SeStage *se, int k)
{
    const uint32_t *sc = se->script[k];
    uint32_t n = 0;
    while (n + 2 < SE_SCRIPT_DW && (sc[n] & 0xFFFFu) < 0x16u && (sc[n] >> 16)) {
        uint32_t op = sc[n] & 0xFFFFu, idx = op == 9 ? sc[n + 1] : op == 10 ? sc[n + 2] : 0xFFFFFFFFu;
        if (idx != 0xFFFFFFFFu) return idx >= se->e0 && idx < se->e0 + (uint32_t)se->nem ? (int)(idx - se->e0) : -1;
        n += (sc[n] >> 16) + (op == 21 ? sc[n + 1] : 0);   /* RandomPick: its list follows (se_tables_load) */
    }
    return -1;
}
/* an emitter's world position: view-space ones (+0x35) through the
 * inverse of the camera's view (d2s_view, row vectors: v = w * V) */
static void se_world(const SeEm *m, float *w)
{
    int j;
    if (!m->view) { memcpy(w, m->pos, 16); return; }
    for (j = 0; j < 3; j++)
        w[j] = (m->pos[0] - d2s_view[12]) * d2s_view[4 * j] + (m->pos[1] - d2s_view[13]) * d2s_view[4 * j + 1] +
               (m->pos[2] - d2s_view[14]) * d2s_view[4 * j + 2];
    w[3] = 1.0f;
}

static int se_tables_load(int st)
{
    SeStage *se = &s_ses[st];
    int32_t row[3];
    uint32_t a, b, r1, e1, i, k, noff = 0, nview = 0;
    se->ok = 0;
    if (!doa2u_xbe_read(X_SE_STAGE_ROWS + doa2u_id(st) * 12u, row, 12) || row[0] < 0) return 0;
    a = (uint32_t)row[1]; b = (uint32_t)row[2];
    se->r0 = doa2u_xbe_u32(X_SE_REC_FIRST + a * 4u); r1 = doa2u_xbe_u32(X_SE_REC_FIRST + a * 4u + 4u);
    se->e0 = doa2u_xbe_u32(X_SE_EM_FIRST + b * 4u); e1 = doa2u_xbe_u32(X_SE_EM_FIRST + b * 4u + 4u);
    if (r1 <= se->r0 || r1 - se->r0 > SE_RECS || e1 <= se->e0 || e1 - se->e0 > SE_EMS) {
        fprintf(stderr, "[%s] stage sounds: records %u-%u, emitters %u-%u: over the interpreter's %d / %d\n",
                tag(st), se->r0, r1 - 1, se->e0, e1 - 1, SE_RECS, SE_EMS);
        return 0;
    }
    se->nrec = (int)(r1 - se->r0); se->nem = (int)(e1 - se->e0);
    for (i = 0; i < (uint32_t)se->nem; i++) {
        uint8_t e[0x48];
        SeEm *m = &se->em_def[i];
        if (!doa2u_xbe_read(X_SE_EMITTERS + (se->e0 + i) * 0x48u, e, 0x48)) return 0;
        memset(m, 0, sizeof *m);
        memcpy(m->pos, e, 16);
        memcpy(&m->se, e + 0x20, 4);
        memcpy(&m->base, e + 0x24, 4);
        memcpy(&m->min, e + 0x28, 4); memcpy(&m->max, e + 0x2C, 4); memcpy(&m->rolloff, e + 0x30, 4);
        m->atten = e[0x34]; m->view = e[0x35];
        /* the stage bank's only (another bank's emitter stays silent);
         * view-space ones (+0x35, Burai Zenin's) are placed through the
         * inverse view each frame (se_world) */
        if ((m->se & 0xFF00u) != 0x4000u) { m->off = 1; noff++; }
        if (m->view) nview++;
    }
    /* each script up to its end opcode (>= 0x16), sizes in dwords */
    for (k = 0; k < (uint32_t)se->nrec; k++) {
        uint32_t va = doa2u_xbe_u32(X_SE_SCRIPTS + (se->r0 + k) * 4u), n = 0;
        memset(se->script[k], 0xFF, sizeof se->script[k]);
        if (!va) continue;
        for (;;) {
            uint32_t w, len;
            if (n >= SE_SCRIPT_DW || !doa2u_xbe_read(va + n * 4u, &w, 4)) return 0;
            se->script[k][n] = w;
            if ((w & 0xFFFFu) >= 0x16u) break;
            len = w >> 16;
            if (!len || n + len > SE_SCRIPT_DW || (len > 1 && !doa2u_xbe_read(va + n * 4u + 4u, &se->script[k][n + 1], (len - 1) * 4u))) return 0;
            /* 2026-12-20: RandomPick (op 21) is followed by its list of
             * picks, outside the op's length (se_op steps over it). Read
             * as an opcode, the first pick (an emitter index, >= 0x16)
             * ended the script there: 46 records (Miyama, Ray House,
             * Safari, Great Wall, Downtown) lost everything after their
             * first RandomPick. Ray House's break records 331-333 stopped
             * inside their untaken surround branch and never reached the
             * Else that plays the hit (the user: the wall slams had lost
             * their sound). */
            if ((w & 0xFFFFu) == 21u && len > 1) {
                uint32_t picks = se->script[k][n + 1];
                if (n + len + picks > SE_SCRIPT_DW || (picks && !doa2u_xbe_read(va + (n + len) * 4u, &se->script[k][n + len], picks * 4u))) return 0;
                len += picks;
            }
            n += len;
        }
    }
    /* the splat: the stage's splat record and the first emitter its script selects */
    se->splat_rec = se->splat_em = -1;
    if (k_g[st].splat_rec >= 0 && (uint32_t)k_g[st].splat_rec >= se->r0 && (uint32_t)k_g[st].splat_rec < r1) {
        se->splat_rec = (int)((uint32_t)k_g[st].splat_rec - se->r0);
        se->splat_em = se_rec_em(se, se->splat_rec);
    }
    if (!(se->pos_buf = xbox_HeapAllocHigh(SE_EMS * 16u, 16))) return 0;
    se->ok = 1;
    fprintf(stderr, "[%s] stage sounds: records %u-%u, emitters %u-%u (%u view-space, %u of another bank: silent), splat record %d emitter %d\n",
            tag(st), se->r0, r1 - 1, se->e0, e1 - 1, nview, noff, se->splat_rec, se->splat_em);
    fflush(stderr);
    return 1;
}

/* DOA3's SE layer. The stage bank's slot (key 0x4000), -1 when none is loaded. */
static int se_slot(void)
{
    int s;
    for (s = 0; s < 7; s++) if (MEM32(A_BANK_KEYS + (uint32_t)s * 4u) == 0x4000u) return s;
    return -1;
}
/* DOA3's guard for stage SEs (0xE8900): not on the title / menus' own scenes. */
static int se_allowed(void)
{
    uint8_t scene = MEM8(A_SCENE), menu = MEM8(A_MENU_STATE);
    return ((menu != 1 && menu != 9) || scene != 2) && scene != 0;
}
static int se_playing(uint32_t id)   /* 0xA63C0: a channel with this id is playing */
{
    uint32_t sv = edi;
    int r;
    edi = id;
    PUSH32(esp, 0); sub_000A63C0();
    r = (int)eax;
    edi = sv;
    return r != 0;
}
/* the volume (-100..0) in mB as PlaySEFromBank (0xA53F0) computes it */
static uint32_t se_mb(int vol)
{
    float lin = vol == 0 ? (float)(int32_t)MEM32(A_SE_MASTER) : ((float)vol + 100.0f) * (float)(int32_t)MEM32(A_SE_MASTER) * 0.01f;
    uint32_t r;
    PUSH32(esp, f2u(lin));
    PUSH32(esp, 0); sub_000A62C0();
    r = eax;
    esp += 4;
    return r;
}
static void se_set_volume(uint32_t id, int vol)   /* DOA2U 0xFDAA0 */
{
    uint32_t ch, mb = 0;
    int done = 0;
    if (vol < -100) vol = -100;
    if (vol > 0) vol = 0;
    for (ch = A_CHANNELS; ch < A_CHANNELS + CHANNELS * 0x60u; ch += 0x60u) {
        uint32_t buf = MEM32(ch);
        if (!buf || MEM32(ch + 0x44) != id) continue;
        if (!done) { mb = se_mb(vol); done = 1; }
        MEM32(ch + 0x50) = mb;
        PUSH32(esp, mb); PUSH32(esp, buf);
        PUSH32(esp, 0); sub_001F1D89();   /* SetVolume */
    }
}
static void se_stop(uint32_t id)   /* DOA2U StopSoundEffectById 0xFCB40 */
{
    uint32_t ch;
    for (ch = A_CHANNELS; ch < A_CHANNELS + CHANNELS * 0x60u; ch += 0x60u) {
        uint32_t buf = MEM32(ch);
        if (!buf || MEM32(ch + 0x44) != id) continue;
        MEM32(ch + 0x5C) = 0;   /* not to be resumed after a pause */
        PUSH32(esp, buf);
        PUSH32(esp, 0); sub_001F1E1D();   /* Stop */
    }
}
static int se_em_volume(const SeEm *m)   /* with the distance attenuation, as UpdateStageSERecords */
{
    float f = 1.0f, d, dx, dy, dz;
    if (!m->atten) return (int)m->cur;
    if (m->view) { dx = m->pos[0]; dy = m->pos[1]; dz = m->pos[2]; }   /* the camera is the origin */
    else { dx = m->pos[0] - d2s_eye[0]; dy = m->pos[1] - d2s_eye[1]; dz = m->pos[2] - d2s_eye[2]; }
    d = sqrtf(dx * dx + dy * dy + dz * dz);
    if (d > m->max) d = m->max;
    if (d > m->min) f = 1.0f / ((d - m->min) * m->rolloff + 1.0f);
    return (int)((m->cur + 100.0f) * f) - 100;
}
/* DOA2U 0x14A080: play the emitter's SE at its working position; DOA3 places
 * mono voices from the given vec4 each frame (stereo ones it does not). */
/* testing: each play of an emitter that is not a loop already playing */
#define SE_PLAY_LOG(what) do { if (d2s_test()) { \
        fprintf(stderr, "[SE] emitter %u SE 0x%04X at %.2f %.2f %.2f vol %d: %s%s\n", s_se->e0 + (unsigned)e, m->se, \
                m->wpos[0], m->wpos[1], m->wpos[2], se_em_volume(m), what, se_playing(m->se) ? " (was playing)" : ""); fflush(stderr); } } while (0)
static void se_play(int e)
{
    SeEm *m = &s_se->em[e];
    uint32_t sv[4] = { esi, edi, ebx, ecx }, pos = s_se->pos_buf + (uint32_t)e * 16u, bank, wi = m->se & 0xFFu, off;
    int slot = se_slot();
    float md;
    if (m->off || !se_allowed() || slot < 0) { SE_PLAY_LOG("off / not allowed / no bank"); return; }
    /* a position for mono waves only (the bank: {count, offsets}, a wave's
     * WAVEFORMATEX at +4, nChannels at +6) */
    bank = MEM32(A_BANK_DATA + (uint32_t)slot * 4u);
    if (!bank || wi >= MEM32(bank) || !(off = MEM32(bank + 4u + wi * 4u))) { SE_PLAY_LOG("no wave in the bank"); return; }
    SE_PLAY_LOG(MEM16(bank + off + 6u) != 1 ? "plays (stereo)" : "plays");
    if (MEM16(bank + off + 6u) != 1) pos = 0;
    else {
        memcpy((void *)XBOX_PTR(pos), m->wpos, 12);
        MEMF(pos + 12) = 1.0f;
    }
    md = MEMF(A_3D_MIN_DIST);
    MEMF(A_3D_MIN_DIST) = m->min;
    eax = m->se & 0xFFFFu; edx = m->se & 0xFF00u; ecx = 0;
    esi = (uint32_t)se_em_volume(m); edi = pos;
    PUSH32(esp, 0); sub_000A5890();
    MEMF(A_3D_MIN_DIST) = md;
    esi = sv[0]; edi = sv[1]; ebx = sv[2]; ecx = sv[3];
}

/* InitStageSERecords (0x26A840) for the stage's records and emitters. */
static void se_reset(int st)
{
    int i, j;
    /* rollback.487: every emitter's SE is cut, as DOA2U's stop list 0x77ED40
     * (0x4000, 0x4001...: Yozakura's thud 0x1E6E00, Aquarium's three splat
     * records, the ambient loops the records restart) */
    for (i = 0; i < s_se->nem; i++) {
        uint32_t id = s_se->em_def[i].se;
        for (j = 0; j < i && s_se->em_def[j].se != id; j++) {}
        if (j == i && id) se_stop(id);
    }
    for (i = 0; i < s_se->nem; i++) {
        SeEm *m = &s_se->em[i];
        *m = s_se->em_def[i];
        memset(m->wpos, 0, sizeof m->wpos);
        m->cur = m->target = (float)m->base;
        m->fade = 0;
    }
    for (i = 0; i < s_se->nrec; i++) {
        SeRec *r = &s_se->rec[i];
        memset(r, 0, sizeof *r);
        r->em = i < s_se->nem ? i : s_se->nem - 1;
        r->pc = s_se->script[i][0] == 0xFFFFFFFFu ? -1 : 0;
        r->wait = -1;
    }
    s_se->splat_prev[0] = s_se->splat_prev[1] = 0;
    {
        static unsigned s_n;
        if (s_n++ < 8) {
            fprintf(stderr, "[%s] stage sounds reset (bank slot %d)\n", tag(st), se_slot());
            fflush(stderr);
        }
    }
}

static int se_arg(const SeRec *r, int v) { return v == SE_USE_VAR ? r->var : v; }
static int se_select(uint32_t idx) { return idx >= s_se->e0 && idx < s_se->e0 + (uint32_t)s_se->nem ? (int)(idx - s_se->e0) : -1; }
/* GetVariantFlag / XGetAudioFlags conditions (0x26A600): 0 always; 3 the
 * Xbox's surround + Dolby Digital output, never here (stereo); 1 and 2 when
 * DOA2U's variant flag is clear, which this port takes as so. */
static int se_cond(int c) { return c != 3; }

/* one opcode (handler table 0x7AD5A0); the record's pc moves past it */
static void se_op(int k)
{
    SeRec *r = &s_se->rec[k];
    const uint32_t *sc = s_se->script[k], *w = sc + r->pc;
    uint32_t op = w[0] & 0xFFFFu, len = w[0] >> 16;
    int run = r->skip == 0, a1 = (int)w[1];
    SeEm *m = &s_se->em[r->em];
    if (!len) { r->pc = -1; return; }
    if (r->pc + (int)len > SE_SCRIPT_DW) { r->pc = -1; return; }
    r->pc += (int)len;
    switch (op) {
    case 0: if (run) se_play(r->em); break;                                     /* Play */
    case 1: if (run && !se_playing(m->se)) se_play(r->em); break;               /* PlayIfStopped */
    case 2: if (run) se_stop(m->se); break;                                     /* Stop */
    case 3: if (run) r->wait += a1; break;                                      /* Wait (game speed 1) */
    case 4: if (run) {                                                          /* WaitRandom */
                PUSH32(esp, 0); sub_001B7C48();
                r->wait += (int)eax % ((int)w[2] ? (int)w[2] : 1) + a1;
            } break;
    case 5: if (run) r->stopped = 1; break;                                     /* Halt */
    case 6: if (run) {                                                          /* Restart, n ops skipped */
                /* 0x26A100: only when not skipping. A Restart in an If's
                 * untaken branch (Cyclotron's record 464, the core's hit)
                 * looped the script back to its If every frame. */
                int n = a1, i;
                r->wait = -1; r->stopped = 0; r->cond = 0; r->var = 0;
                r->skip = 1; r->pc = 0;
                for (i = 0; i < n && r->pc >= 0 && (sc[r->pc] & 0xFFFFu) < 0x16u; i++) se_op(k);
                r->skip = 0;
            } break;
    case 7: if (run) {                                                          /* FadeIn */
                m->target = (float)m->base; m->fade = se_arg(r, a1); m->cur = -100.0f;
            } break;
    case 8: if (run) {                                                          /* FadeOut */
                m->target = -100.0f; m->fade = -se_arg(r, a1); m->cur = (float)m->base;
            } break;
    case 9: case 10: if (run) {                                                 /* SelectEmitter */
                int e = se_select((uint32_t)se_arg(r, op == 9 ? a1 : (int)w[2]));
                if (e >= 0) { r->em = e; s_se->em[e].cur = s_se->em[e].target = (float)s_se->em[e].base; }
            } break;
    case 11: if (run) memcpy(m->pos, w + 1, 12); break;                         /* SetPosition */
    case 12: if (run) {                                                         /* SetVolume */
                m->base = se_arg(r, a1);
                m->cur = m->target = (float)m->base;
                if (se_playing(m->se)) se_set_volume(m->se, se_em_volume(m));
            } break;
    case 13: case 14: case 15: break;   /* DOA2U's global SE fades (0xFE950): not ported */
    case 16: if (run) {                                                         /* If */
                if (se_cond(a1)) r->cond = 2; else { r->cond = 1; r->skip = 2; }
            } break;
    case 17: if (r->skip == 0 || r->cond == 1 || r->cond == 2) {                /* ElseIf */
                if (r->cond == 1) { if (se_cond(a1)) { r->cond = 2; r->skip = 0; } }
                else if (r->cond == 2) { r->cond = 3; r->skip = 2; }
            } break;
    case 18: if (r->skip == 0 || r->cond == 1 || r->cond == 2) {                /* Else */
                if (r->cond == 1) { r->cond = 2; r->skip = 0; }
                else if (r->cond == 2) { r->cond = 3; r->skip = 2; }
            } break;
    case 19: if (r->skip == 0 || r->cond != 0) { r->cond = 0; r->skip = 0; } break;   /* EndIf */
    case 20: if (run) {                                                         /* RandomVar */
                PUSH32(esp, 0); sub_001B7C48();
                r->var = (int)eax % ((int)w[2] ? (int)w[2] : 1) + a1;
            } break;
    case 21: {                                                                  /* RandomPick */
                int n = a1;
                if (run && n > 0) { PUSH32(esp, 0); sub_001B7C48(); r->var = (int)w[2 + (int)eax % n]; }
                if (n > 0 && r->pc + n <= SE_SCRIPT_DW) r->pc += n; else r->pc = -1;
            } break;
    default: r->pc = -1; break;
    }
}
/* RunStageSERecordScript (0x269EC0) */
static void se_run(int k)
{
    SeRec *r = &s_se->rec[k];
    unsigned n = 0;
    while (r->pc >= 0 && (s_se->script[k][r->pc] & 0xFFFFu) < 0x16u && r->wait < 1 && !r->stopped) {
        se_op(k);
        if (++n >= 0x200u) return;
    }
    if (r->wait >= 0) r->wait--;
}
/* UpdateStageSERecords (0x26AA10): the scripts, then each playing emitter */
static void se_update(void)
{
    int i;
    for (i = 0; i < s_se->nrec; i++) se_run(i);
    for (i = 0; i < s_se->nem; i++) {
        SeEm *m = &s_se->em[i];
        int changed = 0;
        if (m->off || !se_playing(m->se)) continue;
        se_world(m, m->wpos);
        memcpy((void *)XBOX_PTR(s_se->pos_buf + (uint32_t)i * 16u), m->wpos, 12);
        if (m->fade > 0) { m->cur += (m->target - m->cur) / (float)m->fade; m->fade--; changed = 1; }
        else if (m->fade < 0) { m->cur -= (m->target - m->cur) / (float)m->fade; m->fade++; changed = 1; }
        if (changed || m->atten) se_set_volume(m->se, se_em_volume(m));
        if (m->stop_in > 0 && --m->stop_in == 0) se_stop(m->se);   /* rollback.487: 0xFCEE0's end of the fade */
    }
}
/* The stage's splat SE (Yozakura_PlayWallSplatSE 0x1E6DA0) on DOA3's splat edge */
static void se_splats(int st)
{
    int f;
    if (!k_g[st].splat_pick && (s_se->splat_rec < 0 || s_se->splat_em < 0)) return;
    for (f = 0; f < 2; f++) {
        uint8_t v = MEM8(D2S_PLAYERS + (uint32_t)f * 0x68u + 0x40u);
        int edge = v == 1 && s_se->splat_prev[f] != 1 && d2s_fighter_shown(f) && !MEM8(A_SE_OFF);
        s_se->splat_prev[f] = v;
        if (edge) {
            int rec = s_se->splat_rec, em = s_se->splat_em;
            SeEm *m;
            float b[3];
            if (k_g[st].splat_pick) {   /* the stage's pick, a DOA2U record id */
                int r;
                D2SCrumb c = crumb(st, "splat pick");
                r = k_g[st].splat_pick(f);
                crumb_back(c);
                if (r < 0 || (uint32_t)r < s_se->r0 || (uint32_t)r >= s_se->r0 + (uint32_t)s_se->nrec) continue;
                rec = (int)((uint32_t)r - s_se->r0);
                em = se_rec_em(s_se, rec);
                if (em < 0) continue;
            }
            m = &s_se->em[em];
            d2s_bone_pos(f, 0, b);
            memcpy(m->pos, b, 12); m->pos[3] = 1.0f;
            memcpy(m->wpos, m->pos, 16);
            s_se->rec[rec].stopped = 0;   /* TriggerStageSERecord 0x26A730 */
            if (d2s_test()) { fprintf(stderr, "[%s] wall splat: P%d, record %u, SE 0x%04X\n", tag(st), f + 1, s_se->r0 + (unsigned)rec, m->se); fflush(stderr); }
        }
    }
}
/* rollback.492: FUN_0026A800 (the emitter by DOA2U's global index) and a
 * write of its position, as Ray House's breaks do before triggering their
 * record (0x2A6 / 0x2A7 at the wall point; the record plays 0x2A4 too) */
void d2s_se_emitter_pos(uint32_t em, const float *pos)
{
    int s = d2s_current();
    SeStage *se;
    if (s < 0 || !pos) return;
    se = &s_ses[s];
    if (!se->ok || em < se->e0 || em >= se->e0 + (uint32_t)se->nem) return;
    memcpy(se->em[em - se->e0].pos, pos, 12);
    se->em[em - se->e0].pos[3] = 1.0f;
    se_world(&se->em[em - se->e0], se->em[em - se->e0].wpos);
}
/* A trigger made while the reset is pending (a tier's arrival record, fired
 * in the frame of the bank switch: Aerial Gardens' 135 / 136) waits for it:
 * DOA2U resets the records in StageWorkReset before the new stage's code
 * triggers anything, and se_reset here would wipe the record and its
 * emitter's position. */
#define SE_QUEUE 8
static struct { int st, has_pos; uint32_t rec; float pos[4]; } s_se_q[SE_QUEUE];
static int s_se_nq;
static void se_trigger(int s, uint32_t rec, const float *pos);
void d2s_se_trigger(uint32_t rec, const float *pos)
{
    int s = d2s_current();
    /* not in the KO replay: DOA3 keeps SEs off in its replays (0x596AA5),
     * and that is the rule here. DOA2U differs: TriggerStageSERecord
     * 0x26A730 refuses only while the replay has jumped (0x8A7BE1) or runs
     * backwards (0x8A7ED4), so a forward DOA2U replay plays stage SEs
     * (Burai Zenin's thunder) */
    if (s < 0 || d2s_replay()) return;
    if (s_se_reset && s_se_nq < SE_QUEUE) {
        s_se_q[s_se_nq].st = s;
        s_se_q[s_se_nq].rec = rec;
        s_se_q[s_se_nq].has_pos = pos != NULL;
        if (pos) memcpy(s_se_q[s_se_nq].pos, pos, 16);
        s_se_nq++;
        return;
    }
    se_trigger(s, rec, pos);
}
/* after se_reset: the triggers that waited for it, in order */
static void se_trigger_queued(int st)
{
    int i;
    for (i = 0; i < s_se_nq; i++)
        if (s_se_q[i].st == st) se_trigger(st, s_se_q[i].rec, s_se_q[i].has_pos ? s_se_q[i].pos : NULL);
    s_se_nq = 0;
}
static void se_trigger(int s, uint32_t rec, const float *pos)
{
    SeStage *se;
    SeRec *r;
    se = &s_ses[s];
    if (!se->ok || rec < se->r0 || rec >= se->r0 + (uint32_t)se->nrec) return;
    r = &se->rec[rec - se->r0];
    if (pos && r->em >= 0 && r->em < se->nem) {   /* the record's emitter (GetStageSERecord: *record); NULL: where it is */
        SeEm *m = &se->em[r->em];
        memcpy(m->pos, pos, 16);
        se_world(m, m->wpos);
    }
    r->stopped = 0;   /* TriggerStageSERecord 0x26A730 */
    if (d2s_test()) {
        if (pos) fprintf(stderr, "[%s] SE record %u triggered at %.2f %.2f %.2f\n", tag(s), rec, pos[0], pos[1], pos[2]);
        else fprintf(stderr, "[%s] SE record %u triggered\n", tag(s), rec);
        fflush(stderr);
    }
}
/* the same without a log, for the records a stage triggers every frame */
void d2s_se_resume(uint32_t rec)
{
    int s = d2s_current();
    SeStage *se;
    if (s < 0 || d2s_replay()) return;
    se = &s_ses[s];
    if (!se->ok || rec < se->r0 || rec >= se->r0 + (uint32_t)se->nrec) return;
    se->rec[rec - se->r0].stopped = 0;
}

static void se_frame(int st, int live)
{
    s_se = &s_ses[st];
    if (!s_se->ok || !live || MEM8(A_PAUSED) == 1) return;
    if (s_se_reset) { s_se_reset = 0; se_reset(st); se_trigger_queued(st); }
    se_splats(st);
    se_update();
    if (d2s_test()) {   /* testing: what plays */
        static unsigned s_n;
        if (s_n++ % 300 == 120) {
            int i;
            fprintf(stderr, "[%s] stage sounds:", tag(st));
            for (i = 0; i < s_se->nem; i++)
                fprintf(stderr, " %u:0x%04X %s vol %d", s_se->e0 + (unsigned)i, s_se->em[i].se,
                        se_playing(s_se->em[i].se) ? "playing" : "stopped", se_em_volume(&s_se->em[i]));
            fprintf(stderr, "; eye %.1f %.1f %.1f\n", d2s_eye[0], d2s_eye[1], d2s_eye[2]);
            fflush(stderr);
        }
    }
}

/* PlayFootstepSE (0x99B30; ECX the fighter, AX the step type 1-6, the
 * caller's EBX, ECX, ESI, EDI kept) on an imported stage: DOA2U's
 * footsteps. DOA2U's PlayFootstepSE (0xE5B60) plays table[surface][index]
 * (index type - 2, or a random one of 4-6 for type 1, a walking step); the
 * surface comes from the stage's own function (StageSurfaceSE_*, ported in
 * the stage's file). DOA3's types 1-4 are DOA2U's indexes 0-3 (the same
 * sounds on both, landings and slides); its type 6, a walking step from a
 * random group on surfaces that have one, is DOA2U's walking step; type 5
 * plays nothing on DOA3's default surface, nor here. The guards are
 * PlayCharacterSE's (0x8EE60) but its voice cooldown, which DOA2U never
 * applies to footsteps. */
#define A_SE_MUTE_A     D2S_VA(0x5CC78Cu)
#define A_SE_MUTE_B     D2S_VA(0x5CC764u)
#define A_JANN_IDLE     D2S_VA(0x5C93AAu)
#define A_JANN_IDLE_OFF D2S_VA(0x5C9466u)
#define A_GENRA_SIDE    D2S_VA(0x5A25FEu)
#define A_GAME_TYPE     D2S_VA(0x596A37u)   /* 2 Story */
#define A_SE_REPLAY_ONLY D2S_VA(0x5C931Cu)
/* A stage SE played as a fighter's (PlayCharacterSE 0x8EE60 without its
 * voice cooldown): its guards, the sound (0xA56E0) and the replay's record
 * (0x9AE80). The guest registers are kept. */
static void play_fighter_se(uint32_t f, uint32_t id)
{
    uint32_t p = D2S_PLAYERS + f * 0x68u, sv[4];
    if (MEM8(A_SE_MUTE_A + f * 2u) || MEM8(A_SE_MUTE_B + f * 2u) || !MEM8(p + 0x52)) return;
    if (MEM8(A_JANN_IDLE) && !MEM8(A_JANN_IDLE_OFF) && MEM8(p + 1) == 2 && !MEM8(p + 0x33)) {
        uint16_t c = MEM16(p + 0x2E);
        if (!c || (c >= 0x100 && c <= 0x103)) return;
    }
    if (MEM8(A_GAME_TYPE) == 2) {
        uint32_t gs = MEM8(A_GENRA_SIDE);
        if (gs == f && MEM8(D2S_PLAYERS + (f ^ 1u) * 0x68u + 1) == 0x12) return;
        if (gs == (f ^ 1u) && MEM8(p + 1) == 0x12) return;
    }
    sv[0] = ebx; sv[1] = ecx; sv[2] = esi; sv[3] = edi;
    {   uint32_t se = eax, sd = edx;
        if (!MEM32(A_SE_REPLAY_ONLY)) {
            PUSH32(esp, 0);   /* the volume */
            eax = id; ecx = f;
            PUSH32(esp, 0); sub_000A56E0();
            esp += 4;
        }
        edx = id; eax = f;
        PUSH32(esp, 0); sub_0009AE80();   /* the replay's record of it */
        eax = se; edx = sd;
    }
    ebx = sv[0]; ecx = sv[1]; esi = sv[2]; edi = sv[3];
}
int d2s_footstep(void)
{
    uint32_t f = ecx, p, id;
    int type = (int16_t)LO16(eax), idx, surf, g, s = d2s_current();
    if (s < 0 || f > 1) return 0;
    if (!doa2u_stage_se_ready(s)) return 0;
    p = D2S_PLAYERS + f * 0x68u;
    idx = type > 0 && type <= 6 ? type - 1 : 0;
    if (idx == 4) return 1;
    {   D2SCrumb c = crumb(s, "surface (footstep)");
        surf = k_g[s].surface(MEMF(p + 4), MEMF(p + 0xC));
        crumb_back(c); }
    if (idx == 5) {
        PUSH32(esp, 0); sub_001B7C48();
        idx = 4 + (int)(eax % 3u);
    }
    g = doa2u_stage_step_se(s, surf, idx);
    if (g < 0) return 1;
    id = (uint32_t)g;
    if (d2s_test()) {
        static unsigned s_n;
        if (s_n++ < 12) { fprintf(stderr, "[%s] footstep: P%u type %d surface %d -> SE 0x%04X\n", tag(s), f + 1, type, surf, id); fflush(stderr); }
    }
    play_fighter_se(f, id);
    return 1;
}
/* After PlayBodyFallSoundEffect (0x99A40, ECX the fighter; DOA2U
 * PlayBodyFallSE 0xE5AD0): DOA3's row is DOA2U's common one on every
 * surface; DOA2U plays a second sound on some surfaces (its row's entry 5:
 * Koku An's snow, 84), from the stage's bank (doa2u_stage_fall_se) on the
 * surface the stage's footstep function gives. */
void d2s_body_fall(uint32_t f)
{
    uint32_t p;
    int surf, g, s = d2s_current();
    if (s < 0 || f > 1 || !doa2u_stage_se_ready(s)) return;
    p = D2S_PLAYERS + f * 0x68u;
    {   D2SCrumb c = crumb(s, "surface (body fall)");
        surf = k_g[s].surface(MEMF(p + 4), MEMF(p + 0xC));
        crumb_back(c); }
    if ((g = doa2u_stage_fall_se(s, surf)) < 0) return;
    if (d2s_test()) {
        static unsigned s_n;
        if (s_n++ < 12) { fprintf(stderr, "[%s] body fall: P%u surface %d -> second SE 0x%04X\n", tag(s), f + 1, surf, (unsigned)g); fflush(stderr); }
    }
    play_fighter_se(f, (uint32_t)g);
}

/* DrawCurrentStage (0xE8590, EAX the stage work): its prologue, the stage's
 * own update and draw, its epilogue (0xBD6D0, a tail jump in the original). */
/* ── rollback.486: the shared hooks ───────────────────────────────────── */
#define A_PHASE      D2S_VA(0x596A37u)   /* round phase: 1 fight, 2 KO, 3 the KO replay */
#define A_REC_NOW    D2S_VA(0x5CD560u)   /* the record being written (0x5CD300: the scratch one) */
#define A_REC_PLAY   D2S_VA(0x5CD558u)   /* the record being played */
#define A_WALL_THROW D2S_VA(0x9B2898u)   /* byte a fighter: the wall-throw splat trigger */
int d2s_replay(void) { return MEM8(A_PHASE) == 3; }
int d2s_live_fight(void) { return MEM8(A_SCENE) == 1 && !d2s_replay(); }

/* DOA2U's GroundSlamType (Fighter +0x65) on DOA3 (2026-12-20). DOA2U sets
 * it from AnimDef opcodes (ParseAnimDef 0xDD590: 0x06 -> 1, 0x17 -> 2, 0x73
 * -> 3, 0x88 -> 4; argument counts 0x69DB80). DOA3's ProcessMotionSoundOpcodes
 * (0x8F290) kept 0x06 and 0x17 (Player +0x62) and dropped 0x73 / 0x88. The
 * throws carry 0x06 in both games. The strikes' slam is 0x88, in 11 of the
 * common reaction AnimDefs (anime_cm.bin), where the body hits the floor.
 * DOA3 has the same 11 at the same ids with the 0x88 gone and its 0x1F(1)
 * (+0x4B = 1) in its place, so a heavy strike never set +0x62 on DOA3 and
 * Downtown's floor broke only under throws (the user, 2026-12-20). Here: 4
 * while the fighter's AnimDef (Player +0x2C, CurrentAnimation) is one of
 * those 11 and its read pointer (0x5CC77C + 4f, the AnimDef from DOA3's
 * common table 0x5A0CE4 + 8) is past that 0x1F(1): byte offset `at` (the
 * pointer after it) to `end` (the 0xFFFF). +0x62 when it is set. */
#define A_ANIMDEF_PTR  D2S_VA(0x5CC77Cu)
#define A_ANIMDEF_CM   D2S_VA(0x5A0CE4u)
static const struct { uint16_t id, at, end; } k_slam4[] = {
    { 0x2026, 38, 74 }, { 0x2047, 58, 82 }, { 0x2048, 54, 78 }, { 0x2077, 26, 54 },
    { 0x2087, 30, 34 }, { 0x208A, 30, 34 }, { 0x2128, 30, 34 }, { 0x2129, 30, 34 },
    { 0x21F8, 38, 74 }, { 0x21FA, 26, 62 }, { 0x2241, 30, 54 },
};
int d2s_slam_type(int f)
{
    uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u, cm, start, ptr;
    uint16_t id;
    unsigned i;
    uint8_t t = MEM8(p + 0x62u);
    if (t || f < 0 || f > 1) return t;
    id = MEM16(p + 0x2Cu);
    for (i = 0; i < sizeof k_slam4 / sizeof k_slam4[0]; i++) if (k_slam4[i].id == id) break;
    if (i == sizeof k_slam4 / sizeof k_slam4[0]) return 0;
    cm = MEM32(A_ANIMDEF_CM);
    if (!cm) return 0;
    start = MEM32(cm + 8u + (id & 0x3FFu) * 4u);
    ptr = MEM32(A_ANIMDEF_PTR + (uint32_t)f * 4u);
    if (!start || ptr < start + k_slam4[i].at || ptr > start + k_slam4[i].end) return 0;
    if (MEM16(start + k_slam4[i].at - 4u) != 0x1Fu || MEM16(start + k_slam4[i].at - 2u) != 1u) {   /* not DOA3's data */
        static int s_warned;
        if (!s_warned++) { fprintf(stderr, "[D2S] slam: AnimDef 0x%04X has no 0x1F(1) at %u: strikes' slams off\n", id, k_slam4[i].at); fflush(stderr); }
        return 0;
    }
    return 4;
}

/* DOA2U's stage event (FUN_0014A380, from ProcessWallSplatAndSlamEffects
 * 0x107B60) on DOA3's state edges, once a live fight frame: the stage's
 * event callback decides what DOA2U's rule there gives (the wall types,
 * prop checks and stage groups of 0x107B60 are the stage's: see the guide,
 * 22). */
/* rollback.488: DOA3's 0xA8B10 clears a slam into a wall (+0x62 == 2) in
 * the frame it handles it, so events_frame may never see the 2: a gen hand
 * edit there latches it (Ray House's wall breaks, DOA2U's slam path) */
static uint8_t s_slam_wall_latch[2];
void d2s_slam_wall_seen(uint32_t player)
{
    uint32_t f = (player - D2S_PLAYERS) / 0x68u;
    if (player >= D2S_PLAYERS && f < 2 && d2s_current() >= 0) s_slam_wall_latch[f] = 1;
}
static void stage_event(int s, int f, int kind, int w)
{
    D2SCrumb c = crumb(s, "event");
    k_g[s].event(f, kind, w);
    crumb_back(c);
}
static void events_frame(int s)
{
    static uint8_t prev[2][3];
    int f;
    if (!k_g[s].event || !d2s_live_fight() || MEM8(A_PAUSED) == 1) {
        memset(prev, 0, sizeof prev);
        memset(s_slam_wall_latch, 0, sizeof s_slam_wall_latch);
        return;
    }
    for (f = 0; f < 2; f++) {
        uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
        uint8_t slam = (uint8_t)d2s_slam_type(f), splat = MEM8(p + 0x40u), wt = MEM8(A_WALL_THROW + (uint32_t)f);
        int w = -1, slam_wall = (slam != prev[f][0] && slam == 2) || s_slam_wall_latch[f];
        s_slam_wall_latch[f] = 0;
        if ((slam && slam != prev[f][0]) || slam_wall || (splat && splat != prev[f][1]) || (wt && !prev[f][2]))
            w = doa2u_stage_wall_type2u(s, d2s_area(s), MEMF(p + 4u), MEMF(p + 0xCu), 1.5f, NULL);
        if (d2s_test() && (slam != prev[f][0] || splat != prev[f][1] || slam_wall)) {
            fprintf(stderr, "[%s] fighter %d: slam %u -> %u%s, splat %u -> %u at (%.2f %.2f)\n", tag(s), f, prev[f][0], slam,
                    slam_wall ? " (wall latch)" : "", prev[f][1], splat, MEMF(p + 4u), MEMF(p + 0xCu));
            fflush(stderr);
        }
        if (slam != prev[f][0] && (slam == 1 || slam == 4)) stage_event(s, f, D2S_EV_SLAM_GROUND | slam << 8, w);
        if (slam_wall) stage_event(s, f, D2S_EV_SLAM_WALL, w);
        if (slam_wall && slam != 2) slam = 2;   /* seen: no second event when the 2 shows next frame */
        if (splat != prev[f][1] && splat == 1) stage_event(s, f, D2S_EV_SPLAT, w);
        if (splat != prev[f][1] && splat == 4) stage_event(s, f, D2S_EV_OVER_WALL, w);
        if (wt && !prev[f][2]) stage_event(s, f, D2S_EV_WALL_THROW | wt << 8, w);
        prev[f][0] = slam; prev[f][1] = splat; prev[f][2] = wt;
    }
}

/* The stage's state in the KO replay. DOA3 keeps its own stages' state in
 * each record's +0x50..+0x68 (0x104090 writes it, phases 0-2); the imported
 * stages keep D2S_REPLAY_BYTES a record host-side, by the record's address
 * (the replay buffers are contiguous: 0x99CC0 slices of 300 x 0x250). */
#define RP_SLOTS 8192u
/* rollback.487: the core keeps the stage's area with each record too (the
 * tier byte is DOA3's own, 0 / 1, restored by 0x9A250's SetupFloorAndWalls,
 * which cannot tell a multi-area stage's areas apart): a played frame in
 * another area than the ground's puts that area's ground in. */
static struct { uint32_t at; uint8_t b[D2S_REPLAY_BYTES]; int8_t area, stage; } s_rp[RP_SLOTS];
void d2s_tiers_replay(int s, int area, int play);   /* d2s_tiers.c */
void d2s_replay_save(void)
{
    int s = d2s_current();
    uint32_t r = MEM32(A_REC_NOW), h;
    uint8_t sc = MEM8(A_SCENE), ph = MEM8(A_PHASE);
    if (s < 0 || !r || r == D2S_VA(0x5CD300u) || sc == 0 || sc == 2 || ph > 2) return;
    h = (r / 0x250u) % RP_SLOTS;
    s_rp[h].at = r;
    s_rp[h].area = (int8_t)s_area[s];
    s_rp[h].stage = (int8_t)s;
    memset(s_rp[h].b, 0, D2S_REPLAY_BYTES);
    if (k_g[s].replay) { D2SCrumb c = crumb(s, "replay save"); k_g[s].replay(s_rp[h].b, 0); crumb_back(c); }
}
/* 2026-12-22, the replay's start: DOA2U's ResetStageFrameFlags (0x14C280)
 * raises the stage work's reset (+0x87) when the battle state turns to
 * REPLAY, as at INTRO. What +0x87 resets is each stage's own: Koku An's
 * panels and snowman, Miyama winter's deformation and spray, Yozakura's bone
 * history and kicked petals; Aquarium only stops three SEs (its Init runs
 * from StageWorkReset 0x14C4A0 alone), so a stage whose DOA2U code does less
 * at +0x87 than its port's reset skips the rest while d2s_replay() (aquarium.c).
 * Its replay sync then gives each played record's state (SyncKokuAnPanel-
 * States 0x1EB0D0 and the like). DOA3's replay does not reach Setup-
 * FloorAndWalls (d2s_after_floor), so it is raised here: the stage's reset
 * (d2s_take_reset; a stage tells this one by d2s_replay() and runs only its
 * DOA2U +0x87 part, not its Init: kokuan.c, miyama.c, aquarium.c), its sound
 * records, the shake and the rumble.
 * Not the walls: they are fight state, as at the KO, until the next round.
 * (DOA2U raises it again when a replay jumps to its newest record, 0x8A7BE1
 * with 0x8A7C92; DOA3's replay has no such jump: not ported.) */
static int s_rp_started;   /* this replay's start was seen; cleared by d2s_frame outside replays */
static void replay_start(int s)
{
    void d2s_fx_shake_reset(void);
    void d2s_fx_rumble_reset(void);
    s_se_reset = 1;
    s_reset[s] = 1;
    d2s_fx_shake_reset();
    d2s_fx_rumble_reset();
    if (d2s_test()) { fprintf(stderr, "[%s] the KO replay starts: the stage's round reset (DOA2U +0x87)\n", tag(s)); fflush(stderr); }
}
void d2s_replay_load(void)
{
    int s = d2s_current();
    uint32_t r = MEM32(A_REC_PLAY), h;
    if (s < 0 || !r) return;
    if (!s_rp_started) { s_rp_started = 1; replay_start(s); }
    h = (r / 0x250u) % RP_SLOTS;
    if (d2s_test()) {   /* testing: the played record, twice a second */
        static unsigned s_n;
        if (s_n++ % 30u == 0)
            fprintf(stderr, "[%s] replay: record %08X (pos %.1f) %s, area %d\n", tag(s), r, MEMF(D2S_VA(0x5A2630u)),
                    s_rp[h].at != r ? "not kept" : s_rp[h].stage != s ? "another stage's" : "kept", s_rp[h].at == r ? s_rp[h].area : -1);
    }
    if (s_rp[h].at != r || s_rp[h].stage != s) return;
    if (!area_follows_tier(s) && s_rp[h].area != s_area[s] && s_rp[h].area >= 0) {
        s_area[s] = s_rp[h].area;
        d2s_tiers_replay(s, s_area[s], 1);
        ground_put(s);
    }
    if (k_g[s].replay) { D2SCrumb c = crumb(s, "replay play"); k_g[s].replay(s_rp[h].b, 1); crumb_back(c); }
}
int d2s_head_hit(int f)
{
    int s = d2s_current();
    if (s < 0 || !k_g[s].head_hit || d2s_replay() || f < 0 || f > 1) return 0;
    {   D2SCrumb c = crumb(s, "head hit");
        int r = k_g[s].head_hit(f);
        crumb_back(c);
        return r; }
}
int d2s_height(float x, float z, float *y)
{
    int s = d2s_current();
    int r;
    D2SCrumb c;
    if (s < 0 || !k_g[s].height) return 0;
    c = crumb(s, "height");
    r = k_g[s].height(x, z, y);
    crumb_back(c);
    return r;
}

static void xfx_begin(int s);
static void xfx_install(void);
/* testing: DOA3_YOZTEST_STATES=1, as each stage's draw begins (DOA3's own
 * too) the renderer's registers (nv_state_check) and the game's memory
 * 0x1E0000-0xC60000 are kept per stage; when a stage comes back after
 * another, what differs is logged ([STATES]). Memory that changed by itself
 * while the stage was on screen is left out, and so are the draw lists. */
#define SW_LO 0x1E0000u
#define SW_HI 0xC60000u
typedef struct { int seen; uint32_t *m; uint8_t *vary; } D2SSeen;
void d2s_states_check(void)
{
    static int s_on = -1, s_last = -1, s_prev = -1;
    static unsigned s_here;
    static D2SSeen s_seen[256];
    uint32_t id = MEM8(A_STAGE_BANK + MEM8(A_STAGE_BANK_INDEX)), a, n = (SW_HI - SW_LO) / 4u, i, k = 0, run = 0;
    const uint32_t *g = (const uint32_t *)XBOX_PTR(SW_LO);
    D2SSeen *p = &s_seen[id];
    if (s_on < 0) { const char *v = getenv("DOA3_YOZTEST_STATES"); s_on = v && *v ? atoi(v) : 0; }
    if (!s_on || !d2s_test()) return;
    { uint32_t a0 = eax, c0 = ecx, d0 = edx; d2s_set_rs(0x40100, 0xBD000000u | id); eax = a0; ecx = c0; edx = d0; }
    if ((int)id != s_last) { s_prev = s_last; s_last = (int)id; s_here = 0; fprintf(stderr, "[STATES] stage 0x%02X on screen\n", id); }
    s_here++;
    if (s_here == 30 || s_here == 120) {   /* the stage sounds heard then */
        uint32_t ch;
        fprintf(stderr, "[STATES] stage 0x%02X (after 0x%02X), %u frames in, stage sounds playing:", id, (unsigned)s_prev & 0xFFu, s_here);
        for (ch = A_CHANNELS; ch < A_CHANNELS + CHANNELS * 0x60u; ch += 0x60u)
            if (MEM32(ch) && (MEM32(ch + 0x44) & 0xF000u) == 0x4000u && se_playing(MEM32(ch + 0x44))) fprintf(stderr, " 0x%04X", MEM32(ch + 0x44));
        fputc('\n', stderr);
        fflush(stderr);
    }
    if (s_here < 12) return;
    if (!p->m) { p->m = (uint32_t *)malloc(n * 4u); p->vary = (uint8_t *)calloc(n, 1); if (!p->m || !p->vary) return; }
    if (s_here == 12 && p->seen) {
        for (i = 0; i < n; i++) {
            a = SW_LO + i * 4u;
            if (p->vary[i] || p->m[i] == g[i] || (a >= D2S_VA(0xAD8A78u) && a < D2S_VA(0xC58A94u))) { run = 0; continue; }
            k++;
            if (run++ < 4) fprintf(stderr, "[STATES] stage 0x%02X back after 0x%02X: memory %06X %08X, was %08X\n", id, (unsigned)s_prev & 0xFFu, a, g[i], p->m[i]);
        }
        fprintf(stderr, "[STATES] stage 0x%02X back after 0x%02X: %u dwords differ\n", id, (unsigned)s_prev & 0xFFu, k);
        fflush(stderr);
    }
    if (p->seen && s_here > 12) for (i = 0; i < n; i++) if (p->m[i] != g[i]) p->vary[i] = 1;
    memcpy(p->m, g, n * 4u);
    p->seen = 1;
}
int d2s_draw_current(void)
{
    static uint32_t s_live_seen;
    uint32_t work = eax, sb = ebx, ss = esi, ebp0 = g_seh_ebp, slot;
    int s = d2s_current(), live;
    if (s < 0) return 0;
    slot = MEM8(A_STAGE_BANK_INDEX);
    eax = work;
    PUSH32(esp, 0); sub_000E8500();
    edx = 0x302; ecx = 0x40344; PUSH32(esp, 0); sub_001DDEB0();       /* SRCBLEND */
    MEM32(D2S_VA(0x1EB068)) = 0x302;
    edx = 0x303; ecx = 0x40348; PUSH32(esp, 0); sub_001DDEB0();       /* DESTBLEND */
    MEM32(D2S_VA(0x1EB06C)) = 0x303;
    d2s_set_matrix(A_WORLD_MATRIX);
    PUSH32(esp, 0); sub_000BD5B0();
    /* g_adwStageDrawParams (0x2999F8) ends at 0x4D: the imported stages
     * take the pair most stages have */
    MEM32(D2S_VA(0x596AC4)) = 0x1800; MEM32(D2S_VA(0x5964A4)) = 0x1E00;
    ecx = slot; edx = 0x1800; eax = 0x1E00;
    PUSH32(esp, 0); sub_0017B0B0();
    /* the stage's animation moves on once a live frame (2U: not while
     * StageAnimFrozen; here not in the pause, 0x5A27A0 == 1) */
    live = s_live_seen != d2s_live_frames && MEM8(A_PAUSED) != 1;
    s_live_seen = d2s_live_frames;
    d2s_objs = A_SLOT_OBJS + slot * 0xA00u;
    d2s_texs = A_SLOT_TEXS + slot * 0x640u;
    s_mat_next = 0;
    if (d2s_scratch) {
        D2SCrumb c = crumb(s, "core: events");
        if (live) events_frame(s);
        s_crumb_where = "draw";
        xfx_begin(s);            /* the stage registers its extra effects in its draw */
        if (d2s_test()) { void yoz_test_camera(void); yoz_test_camera(); }   /* DOA3_YOZTEST_CAM */
        s_draw_slot = -1;
        k_g[s].draw(live);
        s_draw_slot = -1;
        xfx_install();           /* into DOA3's flush hooks */
        s_crumb_where = "core: camera shake / rumble";
        if (live) { void d2s_fx_shake_step(void); void d2s_fx_rumble_step(void); d2s_fx_shake_step(); d2s_fx_rumble_step(); }   /* rollback.488: UpdateCameraShake, after the stage's calls */
        s_crumb_where = "core: tiers";
        d2s_tiers_frame(live);   /* rollback.487: fall edges, stairs */
        s_crumb_where = "core: stage sounds";
        se_frame(s, live);
        crumb_back(c);
    }
    /* 2026-12-22: the stage's state into the frame being recorded, once a
     * live frame after its update, where DOA3's Lorelei writes its own
     * (0x104090 from its update 0xFEA30). That writer is Lorelei's alone, so
     * the hook on it (recomp_manual.c) never ran for an imported stage: no
     * replay had a record of them until now. */
    if (live) d2s_replay_save();
    d2s_drawn = s + 1;
    ebx = sb; esi = ss;
    g_seh_ebp = ebp0;
    sub_000BD6D0();   /* tail jump: returns to DrawCurrentStage's caller */
    return 1;
}

/* Once a frame, at its end (d3d4134_frame_done). With DOA3_YOZAKURA_STORY set (testing):
 * screenshots (one every 10 s anywhere, one every 2 s while the test stage
 * is drawn) and, with DOA3_AUTOPAD=1 too, the autopilot that walks the menus
 * into a Story fight from the game's own state: START on the title and the
 * attract loop, the main menu's cursor put on Story (cursor 0x5A0CD7, item ->
 * mode table 0x5A25D4) then A, A through Story's screens; nothing once
 * the stage is drawn. After DOA3_YOZAKURA_SHOTS fight screenshots (12) the
 * game exits, so a test run ends by itself. The test stage is
 * DOA3_YOZTEST_STAGE (hex DOA3 id; default Yozakura's; 0 the Story's own,
 * for a reference run). */
/* A_GAME_MODE defined near top of file */
#define A_MODE_ITEM      D2S_VA(0x9B7B98u)   /* Mode Select: the highlighted item's id */
#define A_MODE_POS       D2S_VA(0x9B7C82u)   /* Mode Select: the carousel position */
extern volatile unsigned short g_autopad_buttons;
extern volatile unsigned char g_autopad_analog;
/* DOA3_YOZTEST_MODE=7 (testing): the autopilot picks Sparring instead of
 * Story and stops at the Stage Select: LEFT until the cursor (0x9B7BAA, an
 * index of the carousel 0x9B76C4) is on the test stage's row, then, once its
 * 3D scene has loaded behind the carousel, screenshots and exit. The screen
 * is told by a stage loading while the game is in its menus (mode 1): the
 * Stage Select loads the highlighted stage (HandleStageDataLoaded); the mode
 * setup 0xD65A0, which also sets the stage cursor, runs at the main menu.
 * rollback.491: DOA3_YOZTEST_MODE=8 the same, then picks it (A) and fights
 * there: the fight runs on the reel's load (no load of its own), the path a
 * player takes; the fight's screenshots as Story's. */
#define A_STAGE_CURSOR   D2S_VA(0x9B7BAAu)
static int s_sel_open;     /* frame the Stage Select opened, 0 = not yet */
static unsigned s_test_loaded_at;   /* frame the test stage loaded there */
static unsigned s_any_loaded_at;    /* frame any stage last loaded there (DOA3_YOZTEST_LOADSHOTS) */
static uint32_t s_any_loaded_id;
static int test_mode(void)
{
    static int s_m = -1;
    if (s_m < 0) { const char *v = getenv("DOA3_YOZTEST_MODE"); s_m = v && *v ? atoi(v) : 2; }
    return s_m;
}
static int test_stage(void)   /* the DOA3 id */
{
    static int s_stage = -1;
    if (s_stage < 0) {
        const char *v = getenv("DOA3_YOZTEST_STAGE");
        s_stage = v && *v ? (int)strtoul(v, NULL, 16) : (int)doa2u_stage_info(D2S_YOZAKURA)->doa3_id;
    }
    return s_stage;
}
static void stage_loaded_in_menu(uint32_t id)
{
    if (!d2s_test() || MEM8(A_GAME_MODE) != 1) return;
    if (!s_sel_open) {
        s_sel_open = (int)s_frames + 1;
        fprintf(stderr, "[YOZTEST] stage select open: stage 0x%02X loaded (frame %u)\n", id, s_frames);
        fflush(stderr);
    }
    if ((int)id == test_stage()) s_test_loaded_at = s_frames;
    s_any_loaded_at = s_frames; s_any_loaded_id = id;
}
/* testing: DOA3_YOZTEST_LOADSHOTS=1, a screenshot 8, 40 and 100 frames after
 * each stage the reel loads (the stages scrolled past, as a player sees them);
 * DOA3_YOZTEST_SCROLL the frames between the cursor's presses (30) */
static int load_shots(void)
{
    static int s_v = -1;
    if (s_v < 0) { const char *v = getenv("DOA3_YOZTEST_LOADSHOTS"); s_v = v && *v ? atoi(v) : 0; }
    return s_v;
}
static unsigned scroll_period(void)
{
    static int s_v = -1;
    if (s_v < 0) { const char *v = getenv("DOA3_YOZTEST_SCROLL"); s_v = v && *v ? atoi(v) : 30; if (s_v < 30) s_v = 30; }
    return (unsigned)s_v;
}
static void load_shots_step(void)
{
    unsigned d;
    if (!load_shots() || !s_any_loaded_at) return;
    d = s_frames - s_any_loaded_at;
    if (d == 8u || d == 40u || d == 100u) {
        fprintf(stderr, "[YOZTEST] reel: stage 0x%02X, %u frames after its load, screenshot\n", s_any_loaded_id, d);
        fflush(stderr);
        d3d8_screenshot_request();
    }
}
static void stage_select_test(void)
{
    static unsigned s_t, s_shots_here, s_presses;
    static int s_want_shots = -1;   /* DOA3_YOZTEST_SELSHOTS: screenshots of the reel, one a second (3) */
    uint32_t n = MEM8(A_STAGE_COUNT), cur = MEM8(A_STAGE_CURSOR), i, want = 0xFF;
    int s = doa2u_stage_find((unsigned)test_stage());
    s_t++;
    load_shots_step();
    if (s >= 0) for (i = 0; i < n && i < 32; i++) if (MEM8(A_STAGE_ORDER + i) == k_g[s].row) want = i;
    if (s_t < 90) return;                        /* the screen's opening */
    if (s_t % 120 == 0 && s_shots_here == 0) { fprintf(stderr, "[YOZTEST] stage select: cursor %u, want %u, %u rows, presses %u\n", cur, want, n, s_presses); fflush(stderr); }
    {   /* rollback.495 testing: DOA3_YOZTEST_BACK=n, once on the test stage, n
         * more LEFT then RIGHT back to it: the reel shows it again from the
         * copy still in its slot (no load) */
        static int s_back = -1, s_phase, s_moved;
        static unsigned s_at, s_btn;
        unsigned per = scroll_period();
        if (s_back < 0) { const char *v = getenv("DOA3_YOZTEST_BACK"); s_back = v && *v ? atoi(v) : 0; }
        if (s_back > 0 && s_phase < 2 && (s_at || cur == want)) {
            if (!s_at) s_at = s_t;
            if (s_t < s_at + 240u) return;            /* the test stage's reel first */
            if (s_t % per == 0) {
                s_btn = 0;
                if (s_phase == 0 && s_moved >= s_back) s_phase = 1;
                if (s_phase == 0) { s_moved++; s_btn = 0x0004; fprintf(stderr, "[YOZTEST] stage select: away LEFT %d\n", s_moved); }
                else if (s_moved > 0) { s_moved--; s_btn = 0x0008; fprintf(stderr, "[YOZTEST] stage select: back RIGHT\n"); }
                else { s_phase = 2; s_test_loaded_at = s_frames; fprintf(stderr, "[YOZTEST] stage select: back on the test stage (cursor %u)\n", cur); }
                fflush(stderr);
            }
            if (s_phase < 2) { if (s_t % per < 6) g_autopad_buttons = (unsigned short)s_btn; return; }
        }
    }
    if (cur != want && s_presses < 40) {
        unsigned per = scroll_period();
        if (s_t % per < 6) { g_autopad_buttons = 0x0004; if (s_t % per == 0) s_presses++; }   /* LEFT */
        return;
    }
    if (!s_test_loaded_at || s_frames < s_test_loaded_at + 180) return;   /* its scene, then the carousel back */
    if (s_want_shots < 0) { const char *v = getenv("DOA3_YOZTEST_SELSHOTS"); s_want_shots = v && *v ? atoi(v) : 3; if (s_want_shots < 1) s_want_shots = 1; }
    {   /* rollback.491 testing: DOA3_YOZTEST_VARSTEP 1 / 2: DOWN / UP between the screenshots (the variant), 3 one DOWN after the first */
        static int s_vs = -1;
        if (s_vs < 0) { const char *v = getenv("DOA3_YOZTEST_VARSTEP"); s_vs = v && *v ? atoi(v) : 0; }
        if (s_vs && s_shots_here && (s_vs < 3 || s_shots_here == 1) && s_t % 60 >= 20 && s_t % 60 < 26) g_autopad_buttons = s_vs == 2 ? 0x0001 : 0x0002;
    }
    if (test_mode() == 8) {   /* rollback.491 testing: pick it and fight there (the menus' own load path) */
        static int s_picked;
        if (s_t % 30 < 6) g_autopad_analog = 1;   /* A */
        if (!s_picked && s_t % 30 == 0) { s_picked = 1; fprintf(stderr, "[YOZTEST] stage select: picking cursor %u\n", cur); fflush(stderr); }
        return;
    }
    if (s_t % 60 == 0 && s_shots_here < (unsigned)s_want_shots) {
        fprintf(stderr, "[YOZTEST] stage select: cursor %u (the test stage's %u), screenshot\n", cur, want);
        fflush(stderr);
        d3d8_screenshot_request();
        {   /* testing: DOA3_YOZTEST_TRACE also traces a Stage Select frame (the first screenshot's) */
            const char *v = getenv("DOA3_YOZTEST_TRACE");
            if (v && *v && s_shots_here == 0) { extern volatile LONG g_doa3_trace_request; InterlockedExchange(&g_doa3_trace_request, 1); }
        }
        if (++s_shots_here == (unsigned)s_want_shots) {
            fprintf(stderr, "[YOZTEST] stage select screenshots taken; exiting\n");
            fflush(stderr);
            ExitProcess(0);
        }
    }
}
/* rollback.490: the test stage into the fight list (0x5B1440), from the
 * list builders (recomp_manual.c) and each frame of a fight mode. The
 * builders run in the frame whose stage load reads the list's first entry,
 * so a frame-end write alone missed the first fight (Tag Battle loaded
 * DOA3's own stage there, the test stage only for the next fight). */
void d2s_test_fight_list(void)
{
    uint32_t k;
    int st;
    if (!d2s_test() || !(st = test_stage())) return;
    for (k = 0; k < STORY_FIGHTS && MEM8(A_STORY_STAGES + k) != 0xFFu; k++)
        MEM8(A_STORY_STAGES + k) = (uint8_t)st;
    {   /* DOA3_YOZTEST_STAGE2 (hex): every second fight on that stage */
        const char *v = getenv("DOA3_YOZTEST_STAGE2");
        if (v && *v) for (k = 1; k < STORY_FIGHTS && MEM8(A_STORY_STAGES + k) != 0xFFu; k += 2) MEM8(A_STORY_STAGES + k) = (uint8_t)strtoul(v, NULL, 16);
    }
    {   /* DOA3_YOZTEST_OPP=n: Story's opponents (0x59D04C, a character a fight), first costume (0x5B1454) */
        const char *v = getenv("DOA3_YOZTEST_OPP");
        if (v && *v && MEM8(D2S_VA(0x59D04Cu)) != 0xFFu)
            for (k = 0; k < STORY_FIGHTS && MEM8(D2S_VA(0x59D04Cu) + k) != 0xFFu; k++) { MEM8(D2S_VA(0x59D04Cu) + k) = (uint8_t)atoi(v); MEM8(D2S_VA(0x5B1454u) + k) = 0; }
    }
}
unsigned short d2s_test_buttons;   /* testing: P1's pad in a fight (stage tests) */
unsigned char d2s_test_analog;
void d2s_test_exit(void) { fflush(stderr); ExitProcess(0); }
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
    if (s_sel_open && test_mode() == 7) {
        stage_select_test(); return;
    }
    if (s_sel_open && test_mode() == 8 && mode == 1) { stage_select_test(); return; }
    if (mode == 2 && test_mode() == 7) {   /* a Stage Select run that went into Story: no Stage Select there */
        fprintf(stderr, "[YOZTEST] wanted mode %d (Stage Select) but the game went into Story; exiting\n", test_mode());
        d2s_test_exit();
    }
    {   /* DOA3_YOZTEST_KO=1: quick wins for P1, to see the change to the next
         * fight's stage: P2 on 1 health, P1 walks in, punching and kicking;
         * A now and then through the result */
        static int s_ko = -1;
        static unsigned s_t;
        if (s_ko < 0) { const char *v = getenv("DOA3_YOZTEST_KO"); s_ko = v && *v ? atoi(v) : 0; }
        if (s_ko && mode == 2 && (drawn || MEM8(D2S_VA(0x598E80u)) != 0)) {
            s_t++;
            if (d2s_live_fight()) {
                if ((int16_t)MEM16(D2S_PLAYERS + 0x68u + 0x20u) > 1) MEM16(D2S_PLAYERS + 0x68u + 0x20u) = 1;
                g_autopad_buttons = s_t % 40 < 24 ? (MEMF(D2S_PLAYERS + 4u) < MEMF(D2S_PLAYERS + 0x68u + 4u) ? 0x0008 : 0x0004) : 0;
                g_autopad_analog = s_t % 40 >= 26 && s_t % 40 < 30 ? 2 : s_t % 40 >= 34 && s_t % 40 < 38 ? 8 : 0;
            } else g_autopad_analog = s_t % 30 < 4 ? 1 : 0;
            return;
        }
    }
    if (drawn) { g_autopad_buttons = d2s_test_buttons; g_autopad_analog = d2s_test_analog; return; }   /* a stage test's presses */
    if (!tap) return;
    if (mode == 0) { g_autopad_buttons = 0x0010; return; }          /* START */
    if (mode == 1) {
        /* Mode Select is a carousel of 10 items (RIGHT / LEFT). Its cursor
         * is the position 0x9B7C82; the highlighted item's id is 0x9B7B98
         * (seen: 0 Story, 1 Time Attack, 2 Survival, 3 Tag Battle at
         * positions 0-3, then ids 4, 5, 8 Watch at position 6, 6 Sparring
         * at 7, 14, 10; both Watch and Sparring show Stage Select). RIGHT
         * until the test mode's item is highlighted, then A; after that, A
         * through the mode's screens. (0x5A0CD7, which this used to write,
         * is the controlling player, not a menu cursor.) */
        static int s_chosen;
        int want = test_mode() == 7 || test_mode() == 8 ? 6 : test_mode() == 2 ? 0 : test_mode() == 3 ? 3 : -1;   /* rollback.490: 3 Tag Battle (4 fighters) */
        if (!s_chosen && want >= 0) {
            if (MEM8(A_MODE_ITEM) != (unsigned)want) { g_autopad_buttons = 0x0008; return; }   /* RIGHT */
            fprintf(stderr, "[YOZTEST] mode select: item %d at position %u, A\n", want, MEM8(A_MODE_POS));
            fflush(stderr);
            s_chosen = 1;
        }
        g_autopad_analog = 1;                                          /* A */
        return;
    }
    g_autopad_analog = 1;                                              /* A */
}
/* after the frame's render list 0xAD8A78 (recomp_manual.c sub_00180730):
 * the late effects of the stage drawn this frame */
static void xfx_run_all(int s);
static int s_xfx_failed;
void d2s_late(void)
{
    int s = d2s_drawn - 1;
    if (s >= 0 && s < D2S_COUNT && k_g[s].late) { D2SCrumb c = crumb(s, "late effects"); k_g[s].late(); crumb_back(c); }
    if (s_xfx_failed && s >= 0 && s < D2S_COUNT) xfx_run_all(s);   /* no trampolines: all here, late */
    added_unmark();   /* every list that needed the marks has run, a stage's own (its late hook) too */
}

/* ── DOA2U's extra effects in DOA3's flush (2026-12-10) ────────────────────
 * DOA2U: the fighters are drawn, then FlushRenderQueue (0x288A00) runs
 * ExtraEffectSetupFuncSlots[0..5] (SetExtraEffectFunc 0x286B40, set by the
 * stage's UpdateAndDraw every frame) between its render lists:
 *   slot 0, list 1, slot 1, list 3 (depth-sorted), slots 2 3 4, list 4
 *   (DrawObjectEx flags 0x400), slot 5.
 * DOA3 (0xD3180): the fighters (0x999B0), then the flush 0x180510, then
 * 0x180490 puts every hook back to the stub 0x1A77B0 and empties the lists.
 * 0x180510 runs:
 *   [0xC58A88], the stage list 0xC58A90, [0xC58A8C], the depth-sorted list
 *   (0x180B80), the fighters' shadows, 0x180FA0, [0xB58A80], [0xAD8A70],
 *   the last list 0xAD8A78 (d2s_draw_alpha's), [0xB58A7C].
 * So slot 0 -> 0xC58A88, slot 1 -> 0xC58A8C, slots 2-4 -> 0xAD8A70 (in
 * order; DOA3's stages put their pre-last-list effects there, 0xEA7B0),
 * list 4 -> the last list, slot 5 -> 0xB58A7C. The imported stage takes a
 * DOA3 stage's place: it writes the hooks from its draw as DOA3's stages
 * do (0xEA7B0), and draws in them as their hook functions do, there and
 * then (0x17DF00, d2s_draw_now; d2s_draw_opaque / _alpha follow inside a
 * slot). A stage registers with d2s_extra_effect from its draw, every
 * frame (the slots are cleared before it). */
static const uint32_t k_xfx_hook[4] = { 0xC58A88u, 0xC58A8Cu, 0xAD8A70u, 0xB58A7Cu };
static const uint8_t k_xfx_first[4] = { 0, 1, 2, 5 }, k_xfx_last[4] = { 0, 1, 4, 5 };
static void (*s_xfx[6])(void);
static int s_xfx_stage = -1;
static uint32_t s_xfx_va[4];
void d2s_extra_effect(int slot, void (*fn)(void))
{
    if (slot >= 0 && slot < 6) s_xfx[slot] = fn;
}
static const char *const k_xfx_name[6] = { "extra effect 0", "extra effect 1", "extra effect 2",
                                            "extra effect 3", "extra effect 4", "extra effect 5" };
static void xfx_slots(int s, int a, int b)
{
    int k;
    for (k = a; k <= b; k++)
        if (s_xfx[k]) {
            D2SCrumb c = crumb(s, k_xfx_name[k]);
            s_xfx_cur = k;
            s_xfx[k]();
            s_xfx_cur = -1;
            crumb_back(c);
        }
}
static void xfx_run_all(int s)
{
    if (s != s_xfx_stage) return;
    xfx_slots(s, 0, 5);
}
/* the hook: a guest call (the caller pushed the return slot) */
static void xfx_hook(int h)
{
    uint32_t sv[4] = { ebx, esi, edi, g_seh_ebp };
    int s = d2s_drawn - 1;
    /* only for the stage drawn this frame (a flush with stale hooks runs nothing) */
    if (s >= 0 && s == s_xfx_stage) xfx_slots(s, k_xfx_first[h], k_xfx_last[h]);
    ebx = sv[0]; esi = sv[1]; edi = sv[2]; g_seh_ebp = sv[3];
    esp += 4;   /* ret */
}
static void xfx_hook0(void) { xfx_hook(0); }
static void xfx_hook1(void) { xfx_hook(1); }
static void xfx_hook2(void) { xfx_hook(2); }
static void xfx_hook3(void) { xfx_hook(3); }
static void xfx_begin(int s)   /* before the stage's draw */
{
    memset(s_xfx, 0, sizeof s_xfx);
    s_xfx_stage = s;
}
static void xfx_install(void)   /* after it */
{
    static void (*const k_fn[4])(void) = { xfx_hook0, xfx_hook1, xfx_hook2, xfx_hook3 };
    int h, k, any;
    if (s_xfx_failed) return;
    for (h = 0; h < 4; h++) {
        for (any = 0, k = k_xfx_first[h]; k <= k_xfx_last[h]; k++) any |= s_xfx[k] != NULL;
        if (!any) continue;
        if (!s_xfx_va[h] && !(s_xfx_va[h] = d2s_guest_fn_raw(k_fn[h]))) {
            s_xfx_failed = 1;   /* d2s_late runs them all instead */
            fprintf(stderr, "[DOA2U STAGES] extra effects: no trampoline for DOA3's hook 0x%06X; run after the last list\n", k_xfx_hook[h]);
            return;
        }
        MEM32(D2S_VA(k_xfx_hook[h])) = s_xfx_va[h];   /* as DOA3's stages write them (0xEA7B0) */
    }
}
void d2s_frame(void)
{
    static int s_max = -1;
    static unsigned s_exit_at;
    int drawn = d2s_drawn != 0;
    d2s_drawn = 0;
    d2s_live_frames++;
    if (!d2s_replay()) s_rp_started = 0;   /* the next KO replay's start (replay_start) */
    { void d2s_time_step_frame(void); d2s_time_step_frame(); }   /* rollback.487 */
    {   /* testing (2026-12-12): DOA3_STAGESHOTS=1, passive, for hand tests:
         * screenshots 30, 120 and 300 frames after the stage in the bank or
         * the game mode changes (the Stage Select reel's stage, then the
         * fight on it, are two changes), any stage, each logged with the
         * imported stage's fog row. Nothing else is driven. */
        static int s_on = -1;
        static unsigned s_n, s_at;
        static uint32_t s_key = 0xFFFFFFFFu;
        uint32_t id = MEM8(A_STAGE_BANK + MEM8(A_STAGE_BANK_INDEX)), mode = MEM8(A_GAME_MODE), key = id | mode << 8;
        if (s_on < 0) { const char *v = getenv("DOA3_STAGESHOTS"); s_on = v && *v == '1'; }
        if (s_on) {
            s_n++;
            if (key != s_key) {
                s_key = key; s_at = s_n;
                fprintf(stderr, "[STAGESHOTS] stage 0x%02X, game mode %u (frame %u)%s\n", id, mode, s_n, drawn ? ", imported stage drawn" : "");
                fflush(stderr);
            }
            if (s_n - s_at == 30u || s_n - s_at == 120u || s_n - s_at == 300u) {
                int s = d2s_current();
                const D2SStageTables *t = s >= 0 ? d2s_tables(s) : NULL;
                fprintf(stderr, "[STAGESHOTS] screenshot: stage 0x%02X%s%s, game mode %u, %u frames after the change; fog now (0xA49780) mode %u rgb %.3f %.3f %.3f start %.2f end %.2f",
                        id, s >= 0 ? " " : "", s >= 0 ? tag(s) : "", mode, s_n - s_at, MEM32(D2S_VA(0xA49780)),
                        MEMF(D2S_VA(0xA49788)), MEMF(D2S_VA(0xA4978C)), MEMF(D2S_VA(0xA49790)), MEMF(D2S_VA(0xA49794)), MEMF(D2S_VA(0xA49798)));
                if (t) fprintf(stderr, "; the stage's row rgb %.3f %.3f %.3f start %.2f end %.2f",
                               d2s_u2f(t->fog[2]), d2s_u2f(t->fog[3]), d2s_u2f(t->fog[4]), d2s_u2f(t->fog[5]), d2s_u2f(t->fog[6]));
                fprintf(stderr, "\n");
                fflush(stderr);
                d3d8_screenshot_request();
            }
        }
    }
    if (!d2s_test()) return;
    if (s_max < 0) { const char *v = getenv("DOA3_YOZAKURA_SHOTS"); s_max = v && *v ? atoi(v) : 12; }
    s_frames++;
    /* DOA3_YOZTEST_STAGE (hex): the stage the Story fights are put on. With
     * DOA3_YOZTEST_TRACE=n, the n-th fight frame is traced (mtrace_manual_*,
     * the game's own Debug > "Trace the next frame"). */
    {
        static int s_trace = -1;
        static unsigned s_fight;
        int st = test_stage();
        if (s_trace < 0) { const char *v = getenv("DOA3_YOZTEST_TRACE"); s_trace = v && *v ? atoi(v) : 0; }
        if (MEM8(A_GAME_MODE) == 2 || MEM8(A_GAME_MODE) == 9) {   /* rollback.490: 9 Tag Battle; the Story fights' stages (StoryModeInit 0x76E50 builds them; 0xFF ends) */
            d2s_test_fight_list();
            if (drawn || (!st && MEM8(A_STAGE_BANK + MEM8(A_STAGE_BANK_INDEX)) >= 0x32)) s_fight++;
            if (!st && s_fight > 300) drawn = 1;   /* a reference run's screenshots */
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
    if (test_mode() == 8 && MEM8(A_GAME_MODE) == 1) drawn = 0;   /* the Stage Select reel is not the fight */
    if (drawn) {
        if ((int)s_stage_shots < s_max && s_frames % 120 == 0) {
            d3d8_screenshot_request();
            if (++s_stage_shots == (unsigned)s_max) s_exit_at = s_frames + 90;
        }
    } else if (s_shots < 40 && s_frames % 600 == 0) {
        d3d8_screenshot_request();
        s_shots++;
    }
    if (s_exit_at && s_frames >= s_exit_at) {
        fprintf(stderr, "[YOZTEST] %u fight screenshots taken; exiting\n", s_stage_shots);
        fflush(stderr);
        ExitProcess(0);
    }
}

/* ── rollback.487: shared helpers for the effect engines and the stages ──── */

/* Host functions at guest addresses (d2s_guest_fn_*): 32 trampolines, each
 * answering one VA in the XBE header's range (0x10E00 + 8i, never code),
 * which recomp_lookup_manual resolves before the generated table. Calling
 * convention: the caller pushed (x, z) and the return slot; cdecl. */
#define GFN_BASE 0x00010E00u
#define GFN_N    32
enum { GFN_F = 1, GFN_I, GFN_RAW };
static struct { int kind; void *fn; } s_gfn[GFN_N];
static void gfn_call(int i)
{
    uint32_t sv[4] = { ebx, esi, edi, g_seh_ebp };
    float x = u2f(MEM32(esp + 4u)), z = u2f(MEM32(esp + 8u));
    switch (s_gfn[i].kind) {
    case GFN_F: {
        float y = ((float (*)(float, float))s_gfn[i].fn)(x, z);
        ebx = sv[0]; esi = sv[1]; edi = sv[2]; g_seh_ebp = sv[3];
        g_fp_stack[--g_fp_top & 7] = (double)y;
        esp += 4;
        return; }
    case GFN_I: {
        int r = ((int (*)(float, float))s_gfn[i].fn)(x, z);
        ebx = sv[0]; esi = sv[1]; edi = sv[2]; g_seh_ebp = sv[3];
        eax = (uint32_t)r;
        esp += 4;
        return; }
    case GFN_RAW: ((void (*)(void))s_gfn[i].fn)(); return;
    default: eax = 0; esp += 4; return;
    }
}
#define GFN_T(n) static void gfn_##n(void) { gfn_call(n); }
GFN_T(0) GFN_T(1) GFN_T(2) GFN_T(3) GFN_T(4) GFN_T(5) GFN_T(6) GFN_T(7)
GFN_T(8) GFN_T(9) GFN_T(10) GFN_T(11) GFN_T(12) GFN_T(13) GFN_T(14) GFN_T(15)
GFN_T(16) GFN_T(17) GFN_T(18) GFN_T(19) GFN_T(20) GFN_T(21) GFN_T(22) GFN_T(23)
GFN_T(24) GFN_T(25) GFN_T(26) GFN_T(27) GFN_T(28) GFN_T(29) GFN_T(30) GFN_T(31)
static void (*const k_gfn[GFN_N])(void) = {
    gfn_0, gfn_1, gfn_2, gfn_3, gfn_4, gfn_5, gfn_6, gfn_7, gfn_8, gfn_9, gfn_10, gfn_11, gfn_12, gfn_13, gfn_14, gfn_15,
    gfn_16, gfn_17, gfn_18, gfn_19, gfn_20, gfn_21, gfn_22, gfn_23, gfn_24, gfn_25, gfn_26, gfn_27, gfn_28, gfn_29, gfn_30, gfn_31,
};
static uint32_t gfn_put(int kind, void *fn)
{
    int i;
    if (!fn) return 0;
    for (i = 0; i < GFN_N; i++) if (s_gfn[i].fn == fn && s_gfn[i].kind == kind) return GFN_BASE + (uint32_t)i * 8u;
    for (i = 0; i < GFN_N; i++)
        if (!s_gfn[i].fn) { s_gfn[i].kind = kind; s_gfn[i].fn = fn; return GFN_BASE + (uint32_t)i * 8u; }
    fprintf(stderr, "[DOA2U STAGES] d2s_guest_fn: the %d slots are used\n", GFN_N);
    return 0;
}
uint32_t d2s_guest_fn_f(float (*fn)(float x, float z)) { return gfn_put(GFN_F, (void *)fn); }
uint32_t d2s_guest_fn_i(int (*fn)(float x, float z)) { return gfn_put(GFN_I, (void *)fn); }
uint32_t d2s_guest_fn_raw(void (*fn)(void)) { return gfn_put(GFN_RAW, (void *)fn); }
void *d2s_guest_fn_lookup(uint32_t va)
{
    uint32_t i = (va - GFN_BASE) / 8u;
    if (va < GFN_BASE || (va - GFN_BASE) % 8u || i >= GFN_N || !s_gfn[i].fn) return NULL;
    return (void *)k_gfn[i];
}

/* DOA3's water draws for the imported stages (gen hand edits in 0xE5740 /
 * 0xE66D0, rollback.487) */
static struct { uint8_t set; uint32_t proxy; float crown_k; } s_water[D2S_COUNT];
void d2s_water_style(int s, uint32_t proxy, float crown_k)
{
    if (s < 0 || s >= D2S_COUNT) return;
    s_water[s].set = 1; s_water[s].proxy = proxy; s_water[s].crown_k = crown_k;
}
uint32_t d2s_water_stage(uint32_t doa3_id)
{
    int s = d2s_current();
    return s >= 0 && s_water[s].set && s_water[s].proxy ? s_water[s].proxy : doa3_id;
}
float d2s_water_crown_k(void)
{
    int s = d2s_current();
    return s >= 0 && s_water[s].set ? s_water[s].crown_k : 1.0f;
}

/* The stage SE records beside d2s_se_trigger (DOA2U's global record index) */
static SeRec *se_rec_of(uint32_t rec, SeStage **out)
{
    int s = d2s_current();
    SeStage *se;
    if (s < 0) return NULL;
    se = &s_ses[s];
    if (!se->ok || rec < se->r0 || rec >= se->r0 + (uint32_t)se->nrec) return NULL;
    *out = se;
    return &se->rec[rec - se->r0];
}
void d2s_se_move(uint32_t rec, const float *pos)
{
    SeStage *se;
    SeRec *r = se_rec_of(rec, &se);
    SeEm *m;
    if (!r || !pos || r->em < 0 || r->em >= se->nem) return;
    m = &se->em[r->em];
    memcpy(m->pos, pos, 12);   /* MoveStageSE 0x2668E0: x, y, z of *record */
    se_world(m, m->wpos);
}
void d2s_se_fade_stop(uint32_t rec, int frames)
{
    SeStage *se;
    SeRec *r = se_rec_of(rec, &se);
    SeEm *m;
    if (!r || d2s_replay() || r->em < 0 || r->em >= se->nem) return;
    m = &se->em[r->em];
    if (frames < 1) { se_stop(m->se); m->stop_in = 0; return; }
    /* 0xFCEE0: each playing channel of the SE ramps from its volume to
     * silence over `frames`, then stops; as a FadeOut of the emitter */
    m->target = -100.0f;
    m->fade = -frames;
    m->stop_in = frames;
}
/* rollback.487: every stage SE stopped and the records halted (DOA2U's
 * training modes stop the stage's emitters: StopStageSE); they run again
 * at the next round's reset (StageWorkReset) */
void d2s_se_stop_all(void)
{
    int s = d2s_current(), i, j;
    SeStage *se;
    if (s < 0 || d2s_replay() || !s_ses[s].ok) return;
    se = &s_ses[s];
    for (i = 0; i < se->nem; i++) {
        uint32_t id = se->em_def[i].se;
        for (j = 0; j < i && se->em_def[j].se != id; j++) {}
        if (j == i && id) se_stop(id);
    }
    for (i = 0; i < se->nrec; i++) se->rec[i].pc = -1;
}
int d2s_se_restart(uint32_t rec)
{
    SeStage *se;
    SeRec *r = se_rec_of(rec, &se);
    if (!r || d2s_replay()) return 0;
    /* 0x26A6E0: pc at the script's start, wait -1, halt / skip / cond / var 0 */
    r->pc = se->script[rec - se->r0][0] == 0xFFFFFFFFu ? -1 : 0;
    r->wait = -1; r->stopped = 0; r->skip = 0; r->cond = 0; r->var = 0;
    return 1;
}

/* The camera */
#define A_CAM_SLOT D2S_VA(0x4E023Eu)   /* the camera slot the game activated (0x4DAE90 + 0xC80 * slot) */
int d2s_camera_index(void)
{
    int8_t i = (int8_t)MEM8(A_CAM_SLOT);
    return i >= 0 && i < 5 ? i : -1;
}
int d2s_camera_cut(void)
{
    static unsigned s_at = ~0u;
    static int s_cut;
    static float s_eye[3], s_tgt[3];
    float e[3], t[3], de = 0.0f, dt = 0.0f;
    int k;
    if (s_at == d2s_live_frames) return s_cut;
    s_at = d2s_live_frames;
    e[0] = u2f(MEM32(A_EYE_X)); e[1] = u2f(MEM32(A_EYE_Y)); e[2] = u2f(MEM32(A_EYE_Z));
    t[0] = u2f(MEM32(A_TGT_X)); t[1] = u2f(MEM32(A_TGT_Y)); t[2] = u2f(MEM32(A_TGT_Z));
    for (k = 0; k < 3; k++) { de += (e[k] - s_eye[k]) * (e[k] - s_eye[k]); dt += (t[k] - s_tgt[k]) * (t[k] - s_tgt[k]); }
    s_cut = de > 0.25f || dt > 0.25f;   /* 0x355A0: either moved over 0.5 */
    memcpy(s_eye, e, 12); memcpy(s_tgt, t, 12);
    return s_cut;
}

/* DOA2U's GetStageTimeStep 0x14B2A0 */
#define A_REPLAY_POS D2S_VA(0x5A2630u)   /* float: the KO replay's play position, in frames (ReplayPlayFrame 0x99D00) */
static float s_tstep_pos;
static int s_tstep_replay;
float d2s_time_step(void)
{
    float d;
    if (!d2s_replay() || !s_tstep_replay) return 1.0f;
    d = MEMF(A_REPLAY_POS) - s_tstep_pos;
    return d < -3.0f ? -3.0f : d > 3.0f ? 3.0f : d;
}
void d2s_time_step_frame(void)   /* at each frame's end (d2s_frame) */
{
    s_tstep_pos = MEMF(A_REPLAY_POS);
    s_tstep_replay = d2s_replay();
}

/* The live ground (Suspension Bridge) and run-time wall types (Great Wall) */
uint32_t d2s_ground_grid(void) { return d2s_current() >= 0 ? MEM32(G_GRID) : 0; }
float d2s_ground_scale(void) { return g_d2s_hscale; }
void d2s_ground_ref_y(float ref_y) { if (d2s_current() >= 0) MEMF(G_REF_Y) = ref_y; }
int d2s_wall_count(void) { return d2s_current() >= 0 ? (int)MEM32(G_WALLS) : 0; }
int d2s_wall_set_type(int index, uint32_t doa3_type)
{
    uint32_t at;
    unsigned slot;
    int i, was;
    if (d2s_current() < 0 || index < 0 || (uint32_t)index >= MEM32(G_WALLS)) return -1;
    slot = MEM8(A_STAGE_BANK_INDEX) & 1u;
    at = MEM32(G_DEFS) + (uint32_t)index * 8u + 6u;   /* a definition's type (doa2u_stage.c) */
    was = MEM8(at);
    for (i = 0; i < s_nwmod && s_wmod[i].at != at; i++) {}
    if (i == s_nwmod && s_nwmod < WALL_MODS) {
        s_wmod[s_nwmod].at = at; s_wmod[s_nwmod].was = (uint8_t)was;
        s_wmod[s_nwmod].slot = slot; s_wmod[s_nwmod].epoch = d2s_slot_epoch(slot);
        s_nwmod++;
    }
    MEM8(at) = (uint8_t)doa3_type;
    return was;
}

/* rollback.487: Stage Select variants (d2s.h): DOA2U's groups 0x693370 as a
 * host index per imported stage. A variant is either another DOA3 id
 * (d2s_variants_set) or another look of the same id (d2s_variants_looks:
 * Miyama's seasons, served by the provider under the same T: names). */
static uint8_t s_var_ids[D2S_COUNT][D2S_VARIANTS];
static uint8_t s_var_n[D2S_COUNT];
static int  (*s_var_usable[D2S_COUNT])(int v);
static void (*s_var_apply[D2S_COUNT])(int v);
void d2s_variants_set(int s, const uint8_t *doa3_ids, int n)
{
    if (s < 0 || s >= D2S_COUNT) return;
    if (n > D2S_VARIANTS) n = D2S_VARIANTS;
    if (n < 0) n = 0;
    if (n) memcpy(s_var_ids[s], doa3_ids, (size_t)n);
    s_var_n[s] = (uint8_t)n;
}
void d2s_variants_looks(int s, int n, int (*usable)(int v), void (*apply)(int v))
{
    int i;
    if (s < 0 || s >= D2S_COUNT) return;
    if (n > D2S_VARIANTS) n = D2S_VARIANTS;
    for (i = 0; i < n; i++) s_var_ids[s][i] = (uint8_t)doa3_id(s);
    s_var_n[s] = (uint8_t)(n > 0 ? n : 0);
    s_var_usable[s] = usable;
    s_var_apply[s] = apply;
}
int d2s_variant(int s) { return s >= 0 && s < D2S_COUNT ? s_var[s] : 0; }
/* the variant's tables from DOA2.xbe (by its DOA2U id), its rooms into the
 * stage's presets, and DOA3 made to load the stage and its bank again: a
 * slot or audio bank holding the same id holds another variant's files */
static void variant_reload(int s)
{
    uint32_t k, id = doa3_id(s), bank = k_g[s].env & 0xFFu;
    if (!s_ok[s]) return;
    if (!tables_load(s)) fprintf(stderr, "[%s] variant %d: DOA2U's light / fog tables not read\n", tag(s), s_var[s]);
    if (s_se_name[s] && !se_tables_load(s)) fprintf(stderr, "[%s] variant %d: DOA2U's stage SE records not read\n", tag(s), s_var[s]);
    if (g_i3dl2_rooms != D2S_VA(0x2D3EB8u))
        for (k = 0; k < 2; k++) {
            uint8_t room[0x30];
            if (read_room(doa2u_xbe_u32(X_STAGE_ROOMS + doa2u_id(s) * 8u + k * 4u), room))
                memcpy((void *)XBOX_PTR(g_i3dl2_rooms + ROOM_AT(s, k) * 0x30u), room, 0x30);
        }
    for (k = 0; k < 2; k++)
        if (MEM16(A_LOADED_BY_SLOT + k * 2u) == id) MEM16(A_LOADED_BY_SLOT + k * 2u) = 0xFFFFu;
    /* rollback.491: the slots' records {state, -, id} (0x5B20F6 + 3k; FindStageSlot
     * 0x7C170, and Stage Select's preview start 0xD30B0, which returns at once
     * for the id its slot holds): without this the new look was never loaded */
    for (k = 0; k < 2; k++)
        if (MEM8(D2S_VA(0x5B20F8u) + k * 3u) == (uint8_t)id) MEM8(D2S_VA(0x5B20F8u) + k * 3u) = 0xFFu;
    /* FindQueuedAudioBank 0x86A20: the two loaded banks (0x5B208E / 0x5B2090) */
    if (MEM16(D2S_VA(0x5B208Eu)) == bank) MEM16(D2S_VA(0x5B208Eu)) = 0xFFFFu;
    if (MEM16(D2S_VA(0x5B2090u)) == bank) MEM16(D2S_VA(0x5B2090u)) = 0xFFFFu;
}
int d2s_variant_count(int s) { return s >= 0 && s < D2S_COUNT ? s_var_n[s] : 0; }
static int var_usable(int s, int v)
{
    return v >= 0 && v < s_var_n[s] && (!s_var_usable[s] || s_var_usable[s](v)) &&
           (!s_var_apply[s] || doa2u_stage_variant_ready(s, v));   /* a look needs its files */
}
/* The Stage Select row at list position pos (0x9B76C4[pos]): its imported
 * stage, -1 an imported row of none, -2 DOA3's own row */
int d2s_select_stage_at(int pos)
{
    uint32_t row;
    int s;
    if (pos < 0 || pos >= 0x40) return -2;
    row = MEM8(D2S_VA(0x9B76C4u) + (uint32_t)pos);
    if (row < 0x0Fu) return -2;
    for (s = 0; s < D2S_COUNT; s++) if (s_ok[s] && k_g[s].row == row) return s;
    return -1;
}
/* Stage Select's variant arrows (0xD83B0 override) on an imported row:
 * pad bit 1 left, 2 right; 1 when the variant moved (DOA3 then plays its
 * cursor SE 0x23 and loads the preview again: 0xCD700 gives the same id,
 * whose slot variant_reload cleared) */
static int s_sel_stage = -1;
static unsigned long long s_sel_tick;
static int s_sel_var_pending = -1;   /* rollback.491: the stage whose look moved, until its preview shows */
int d2s_select_variant_take_pending(uint32_t id)
{
    int s = s_sel_var_pending;
    if (s < 0 || doa3_id(s) != id) return 0;
    s_sel_var_pending = -1;
    return 1;
}
int d2s_select_variant_arrows(int s, unsigned pad_bits)
{
    int moved = 0;
    s_sel_stage = s;
    s_sel_tick = GetTickCount64();
    if (s < 0) return 0;
    if (pad_bits & 1u) moved = d2s_variant_step(s, -1);
    else if (pad_bits & 2u) moved = d2s_variant_step(s, 1);
    if (moved) s_sel_var_pending = s;
    if (pad_bits & 3u) {
        fprintf(stderr, "[%s] stage select: pad %X, variant %d of %d%s (up %d, down %d)\n", tag(s), pad_bits & 3u, s_var[s], s_var_n[s],
                moved ? ", moved" : "", d2s_variant_can_step(s, -1), d2s_variant_can_step(s, 1));
        fflush(stderr);
    }
    return moved;
}
/* Stage Select's up / down arrows (0xD2760 hand edits) at list position
 * pos: -1 a DOA3 row (DOA3's own test on its variant byte), else 1 when an
 * imported row's host variant can move that way (dir -1 up, 1 down). DOA3
 * draws the down arrow for a variant byte of 0, which imported rows past
 * the 16-byte array read. */
int d2s_select_arrow(int pos, int dir)
{
    int s = d2s_select_stage_at(pos);
    if (s == -2) return pos >= 0x10 ? 0 : -1;
    return s >= 0 && d2s_variant_can_step(s, dir);
}
void d2s_select_row_seen(int pos)   /* a DOA3 row highlighted (0xD83B0 on DOA3's rows) */
{
    s_sel_stage = d2s_select_stage_at(pos) >= 0 ? d2s_select_stage_at(pos) : -1;
    s_sel_tick = GetTickCount64();
}
/* LoadStageFiles 0x86120 (AL the id): a stage with looks loads the player's
 * pick when Stage Select had its row highlighted just now (the preview, the
 * fight it picked), else a random usable one (Random, Arcade / Story,
 * Survival, Time Attack, Team, Watch: DOA2U's random season); the look
 * stays through the fight's rounds and replays (no reload between them) */
void d2s_before_load(uint32_t id)
{
    int s = doa2u_stage_find(id);
    if (s < 0 || !s_ok[s] || s_var_n[s] < 2 || !s_var_apply[s]) return;
    if (s_sel_stage == s && GetTickCount64() - s_sel_tick < 3000u) {
        s_var_apply[s](s_var[s]);
        return;
    }
    if (d2s_variant_pick_random(s) < 0) return;
    s_var_apply[s](s_var[s]);
    fprintf(stderr, "[%s] automatic pick: variant %d\n", tag(s), s_var[s]);
    fflush(stderr);
}
int d2s_variant_select(int s, int v)
{
    if (s < 0 || s >= D2S_COUNT || !var_usable(s, v)) return 0;
    if (s_var[s] == v) return 1;
    if (!doa2u_stage_set_variant(s, v)) return 0;
    s_var[s] = (uint8_t)v;
    variant_reload(s);
    if (s_var_apply[s]) s_var_apply[s](v);
    fprintf(stderr, "[%s] variant %d\n", tag(s), v);
    fflush(stderr);
    return 1;
}
int d2s_variant_step(int s, int dir)
{
    int v;
    if (s < 0 || s >= D2S_COUNT || s_var_n[s] < 2) return 0;
    for (v = s_var[s] + dir; v >= 0 && v < s_var_n[s]; v += dir)
        if (var_usable(s, v)) return d2s_variant_select(s, v);
    return 0;
}
int d2s_variant_can_step(int s, int dir)
{
    int v;
    if (s < 0 || s >= D2S_COUNT || s_var_n[s] < 2) return 0;
    for (v = s_var[s] + dir; v >= 0 && v < s_var_n[s]; v += dir) if (var_usable(s, v)) return 1;
    return 0;
}
int d2s_variant_pick_random(int s)
{
    int v, n = 0, pick[D2S_VARIANTS];
    if (s < 0 || s >= D2S_COUNT || s_var_n[s] < 2) return -1;
    for (v = 0; v < s_var_n[s]; v++) if (var_usable(s, v)) pick[n++] = v;
    if (!n) return -1;
    v = pick[(unsigned)rand() % (unsigned)n];
    d2s_variant_select(s, v);
    return v;
}
