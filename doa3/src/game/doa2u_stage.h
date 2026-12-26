/* DOA2 Ultimate's stages, served from memory (rollback.480: Yozakura; then
 * Koku An). The method: docs/STAGE_IMPORT_GUIDE.md.
 *
 * A stage's files are entries of datahdd.afs on the DOA2 Ultimate disc
 * (DOA2.xbe's StageFileIDs / GameFileList), which the player imports into
 * HDD\D_2U next to the costume archives. The game opens them by the T: names
 * below; the kernel's memory-file layer (xbox_vfile_provider) hands it these
 * bytes, converted to DOA3's layout the first time they are opened:
 *
 *   stage xpr  objects re-laid from DOA2U's (0xA0-byte header, byte-sized
 *              material records, vertex slot 1) to DOA3's (0x60-byte header,
 *              dword-sized records with strips, vertex stream 2); vertex,
 *              index and texture data as they are.
 *   dat        an LNK container: each area's ground in DOA3's form {grid,
 *              wall vertices (x, z), wall definitions, end}, its wall types
 *              and floor values taken to DOA3's; DOA2U's other sections as
 *              they are (doa2u_stage_area_section says which is which).
 *   env bank   DOA2U's env_XX.wva and the footstep waves of game_se.wva.
 *
 * Host-side only: no guest memory is touched in this file. */
#ifndef DOA2U_STAGE_H
#define DOA2U_STAGE_H

#include <stddef.h>
#include <stdint.h>

/* The third DOA2 Ultimate archive (the stages), checked like the other two. */
#define DOA2U_HDD_NAME   "datahdd.afs"
#define DOA2U_HDD_SIZE   267153408u
#define DOA2U_HDD_FNV    0x4952FA68B3A0FB91ull
/* 2026-12-20: DOA2U's music and voices (DOA2\\bgm.afs, DOA2\\voice.afs on its
 * disc), for the stages whose DOA2U code plays its own (recomp/d2s_audio.c:
 * Ray House's remixes and announcer). Optional: without them DOA3's play. */
#define DOA2U_BGM_NAME   "bgm.afs"
#define DOA2U_BGM_SIZE   335177728u
#define DOA2U_BGM_FNV    0xDEDC66941BA97A4Cull
#define DOA2U_VOICE_NAME "voice.afs"
#define DOA2U_VOICE_SIZE 21843968u
#define DOA2U_VOICE_FNV  0x72AB9E517BCA6E47ull

/* The stages, by index. */
#define D2S_YOZAKURA     0
#define D2S_KOKUAN       1
#define D2S_AQUARIUM     2
#define D2S_BIOLAB       3
#define D2S_BURAIZENIN   4
#define D2S_CYCLOTRON    5
#define D2S_DANGERZONE   6
#define D2S_DOWNTOWN     7
#define D2S_ISLAND       8
#define D2S_MIYAMA       9
#define D2S_RAYHOUSE     10
/* the remaining stages, registered as skeletons (boot returns 0) for the
 * per-stage ports; a tier pair's lower stage and a second look have an
 * index of their own (STAGE_IMPORT_GUIDE.md 22.1) */
#define D2S_SHRINE              11
#define D2S_SAFARI              12
#define D2S_PRAIRIE             13
#define D2S_GREATWALL           14
#define D2S_SUSPBRIDGE          15
#define D2S_CRIMSON             16
#define D2S_CRIMSON_LOWER       17
#define D2S_DEMONSCHURCH        18
#define D2S_DEMONSCHURCH_LOWER  19
#define D2S_DRAGONHILL          20
#define D2S_DRAGONHILL_LOWER    21
#define D2S_WHITESTORM          22
#define D2S_WHITESTORM_LOWER    23
#define D2S_OPERA_BURNING       24
#define D2S_OPERA_PLAIN         25
#define D2S_AERIAL_DAY          26
#define D2S_AERIAL_DAY_LOWER    27
#define D2S_AERIAL_NIGHT        28
#define D2S_AERIAL_NIGHT_LOWER  29
#define D2S_COUNT        30
#define D2S_AREAS        9   /* DOA2U's SubStageID: grounds a stage has at most (Great Wall 9) */
#define D2S_SECTIONS     24  /* a dat's LNK sections the converter handles at most */

typedef struct D2SStageInfo {
    const char *tag;            /* log tag */
    uint8_t doa3_id;            /* its DOA3 stage id: one whose file table row points at dmy.bin (0x4E-0x5D) */
    uint8_t doa2u_id;           /* DOA2.xbe STAGE_ID */
    const char *t_xpr, *t_dat, *t_env;   /* the T: names (16 bytes each in the name table) */
    int areas;                  /* DOA2U SubStageID 0..areas-1 (a stage may define more grounds: Yozakura) */
    /* rollback.487: an upper tier's lower stage, as DOA3's pairs: the lower's
     * DOA3 id (another k_stage entry, loaded in the other stage slot); 0
     * none. The core makes the pair's tier-partner and transition rows
     * (STAGE_IMPORT_GUIDE.md 23.4). */
    uint8_t lower_id;
} D2SStageInfo;

/* An area's ground, from the player's DOA2.xbe (the stage's ground setup
 * functions). Height = (cell & 0xFFF) / 1024 + ref_y + 1, as in DOA3. */
typedef struct D2SGround {
    float cell, ref_y, min_x, min_z, max_x, max_z;
    float hscale;               /* DOA2U's height scale (Ground::Data +4). DOA3 divides heights by a
                                 * fixed 1024 (0xDBE20 / 0xDBFF0 / 0xDC0E0, 0x82220): a ground with
                                 * another scale (Prairie 512, Dragon Hill 256) needs the per-area guest
                                 * scale of STAGE_IMPORT_GUIDE.md 21.3 */
    uint32_t count_x, count_z, walls;
} D2SGround;

#ifdef __cplusplus
extern "C" {
#endif

const D2SStageInfo *doa2u_stage_info(int s);    /* NULL past the last */
int doa2u_stage_find(unsigned doa3_id);         /* the stage with that DOA3 id, -1 none */
/* A stage's grounds (info->areas of them), read from the player's DOA2.xbe
 * the first time; NULL when they cannot be read. */
const D2SGround *doa2u_stage_ground(int s);
/* The converted dat's LNK section holding the area's ground, -1 none. */
int doa2u_stage_area_section(int s, int area);

/* datahdd.afs and DOA2.xbe are in HDD\D_2U with the right sizes. */
int doa2u_stage_imported(void);
/* datahdd.afs alone. */
int doa2u_stage_archive_imported(void);
/* 2026-12-20: bgm.afs and voice.afs (DOA2U's music and voices), both. */
int doa2u_audio_imported(void);
/* Deletes HDD\D_2U\datahdd.afs and DOA2.xbe (a file already gone counts). */
int doa2u_stage_remove(char *err, size_t errlen);
/* Finds every stage's entries in datahdd.afs and installs the memory-file
 * provider (once). 1 when any stage can be served. */
int doa2u_stage_init(void);
/* 1 when stage s can be served. */
int doa2u_stage_ready(int s);

/* A stage's Stage Select name and preview from DOA2U's own Stage Select
 * sprites (spStgsel.xpr in datahdd.afs), as linear images: the name as alpha
 * (right-aligned like DOA3's names), the preview as B, G, R, A. 1 when both
 * were found. */
#define D2S_NAME_W 256
#define D2S_NAME_H 16
#define D2S_NAME_COLS 205   /* the name sprite's width in it: DOA2U's name strips (DOA3's are 149) */
#define D2S_PREV_W 128
#define D2S_PREV_H 64
/* rollback.490: the Stage Select lists DOA2U puts the stage on, from its own
 * select table (0x6E22A4: spans {start, count} at the table's head, read by
 * SetupSelectionIDArraySpan 0x1354A0; FUN_001357A0 takes span 2 for single
 * fights, span 1 for Tag and Team): bit 0 singles, bit 1 Tag; 0 when the
 * stage has no row (Miyama), -1 when DOA2.xbe cannot be read. */
int doa2u_stage_select_lists(int s);
int doa2u_stage_select_art(int s, uint8_t name_a8[D2S_NAME_W * D2S_NAME_H], uint8_t preview_bgra[D2S_PREV_W * D2S_PREV_H * 4]);
/* DOA2U's small "DEAD OR ALIVE 2 ULTIMATE" logo (spLogo.xpr) as one linear
 * image, B, G, R, A: its sprites' rows from D2S_LOGO_TOP on. 1 when found. */
#define D2S_LOGO_W 256
#define D2S_LOGO_H 64
#define D2S_LOGO_TOP 4
int doa2u_stage_logo_art(uint8_t bgra[D2S_LOGO_W * D2S_LOGO_H * 4]);

/* A stage's sounds. Its bank holds its env_XX.wva's waves from 0x4000, then
 * the game_se.wva waves DOA2U plays as footsteps on its surfaces.
 * doa2u_stage_step_se gives the DOA3 SE id for DOA2U's footstep table entry
 * [surface][index] (a surface the stage's footstep function returns; index
 * 0-7, PlayFootstepSE 0xE5B60's index), -1 for none or before the bank was
 * built. */
#define D2S_STEP_SURFACES 4
#define D2S_SE_BANK_MAX   0xC0000u   /* a built bank at most: the stage SE buffers d2s.c gives DOA3 (rollback.486) */
int doa2u_stage_step_se(int s, int surface, int index);
/* DOA2U's second body-fall sound on that surface (PlayBodyFallSE 0xE5AD0's
 * row entry 5, e.g. Koku An's snow): its DOA3 SE id in the bank, -1 none. */
int doa2u_stage_fall_se(int s, int surface);
/* Builds the stage's bank if it was not yet (from datahdd.afs); 1 when it
 * can be served. The footstep ids are known from then on. */
int doa2u_stage_se_ready(int s);

/* DOA2U's floor value at (x, z) in an area (GetFloorTypeAtXZ: 15 outside
 * it), as the dat had it before the converter took its values to DOA3's;
 * -1 before the dat was converted. */
int doa2u_stage_floor_type(int s, int area, float x, float z);
/* DOA2U's own wall type (before the converter took it to DOA3's, or cut it)
 * of the area's wall nearest (x, z) within max_d; -1 none or before the dat
 * was converted. *dist (may be NULL) gets the distance. For DOA2U's rules on
 * wall types DOA3 has no counterpart of (0x14, 0x1F, 0x20...). */
int doa2u_stage_wall_type2u(int s, int area, float x, float z, float max_d, float *dist);
/* DOA2U's own nearest-wall rule for a fighter (QueryNearestWall 0x145750,
 * query type 3, as IsNearestWallFallOver 0x105030 uses it): the type of the
 * nearest wall over 0xE that is not 0xFE, at any distance; -1 none. */
int doa2u_stage_wall_nearest2u(int s, int area, float x, float z);
/* DOA2U's danger-wall group FUN_00101B10 (STAGE_ID, SubStageID): 2, 9, 0xD,
 * 0x14, 0x18, 0x1F, 0x21, 0x25, 0x29, 0x2A, 0x31, 0x33, 0x38; 5 in
 * SubStageID 1. There 0x107B60 keeps WallSplatState 4 (a triggered splat on
 * a fall-over wall) and GroundSlamType 2 near one; 0x107550 gives state 4
 * the splat plus the danger damage (0x6A8020). */
int doa2u_danger_group(unsigned doa2u_id, int sub);
/* DOA2U's fall-over wall types (IsFallOverWallType 0x102480): 0x14, 0x15, 0x26 */
int doa2u_fallover_wall(int type);
/* Replays DOA2.xbe's code at [va, va+len) (stores of constants, as the ground
 * setup functions and static initialisers do: MOVSS [m],xmm / MOV [m],imm32 /
 * MOV [m],EAX / XORPS / MOV r,imm32 / MOVSS xmm,[m]), calling store(va, value)
 * per dword stored. 0 when DOA2.xbe cannot be read or the code holds an
 * instruction it does not know (it stops there). */
int doa2u_xbe_replay(uint32_t va, uint32_t len, void (*store)(void *ctx, uint32_t va, uint32_t value), void *ctx);
/* (DOA2.xbe's bytes: doa2u_xbe.h, doa2u_xbe_read / doa2u_xbe_at) */

/* rollback.487: a stage's variants (Miyama's seasons 0x12 / 0x3F / 0x40 /
 * 0x41): the T: names serve variant v's files from then on (its xpr, env
 * bank, dat with its floor map). 0 when v has no files (it stays). */
int doa2u_stage_set_variant(int s, int v);
int doa2u_stage_variant(int s);
int doa2u_stage_variant_ready(int s, int v);
unsigned doa2u_stage_variant_doa2u_id(int s, int v);   /* DOA2U's id of variant v (0: info->doa2u_id) */

/* The converters, for tools and tests too. On success *out is malloc'd. */
int doa2u_stage_convert_xpr(const uint8_t *in, size_t n, uint8_t **out, size_t *out_n, char *err, size_t errlen);
const uint8_t *doa2u_efc_xpr(uint32_t *n);   /* efc0.xpr converted (DOA2U's effect objects), NULL if absent */
/* a converted object's +0x28: skinned, a float weight a vertex after stream 0's vertices (doa2u_stage_convert_xpr) */
#define DOA2U_OBJ_WEIGHTS 0x53544757u
uint8_t *doa2u_hdd_file(const char *name, uint32_t *n);   /* a datahdd.afs entry by name, malloc'd (NULL absent) */
int doa2u_stage_convert_dat(int s, const uint8_t *in, size_t n, uint8_t **out, size_t *out_n, char *err, size_t errlen);

#ifdef __cplusplus
}
#endif

#endif
