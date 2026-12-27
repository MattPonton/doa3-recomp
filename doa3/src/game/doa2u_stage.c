/* DOA2 Ultimate's stages served from memory (rollback.480: Yozakura;
 * Koku An after it). See doa2u_stage.h. The formats are written up in
 * docs/YOZAKURA_PORT.md and docs/KOKUAN_PORT.md, the method in
 * docs/STAGE_IMPORT_GUIDE.md. */
#include "doa2u_stage.h"
#include "doa2u_xbe.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* kernel.h (kept out: this file is host-only) */
typedef const unsigned char *(*xbox_vfile_provider)(const char *xbox_path, uint32_t *size);
void xbox_vfile_set_provider(xbox_vfile_provider fn);
const wchar_t *xbox_path_doa2u_dir(void);   /* kernel_path.c: HDD\D_2U */

static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

/* â”€â”€ the stages â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
 * Per stage: its DOA3 and DOA2U ids, its files in datahdd.afs, the names
 * they are served as, its areas (DOA2U's SubStageID: a ground each), how its
 * dat is laid out and turned into DOA3's, what its wall types and floor
 * values become, and the surfaces its footstep function returns.
 *
 * An area's ground comes from DOA2U's own setup function for it (picked by
 * SetupFloorAndWalls 0x143B10), which only stores constants, as `movss xmm,
 * [constant]` / `movss [field], xmm` and `mov dword [field], imm32`: those
 * three forms are replayed over its bytes. The fields: Ground::Data 0xE0D690
 * (block 0) or Ground::OtherData 0xE0D668 (block 1), both {cell, height
 * scale, ref y, min x, min z, max x, max z, count x, count z}, and the wall
 * counts 0xE0D65C / 0xE0D6FC.
 *
 * The dat: DOA2U's begins with its sections' offsets; a ground is a table
 * of offsets {grid, wall vertices (x, y, z), wall definitions, ...} at the
 * start of a section (`in_sec`, from entry `in_sub`). The output is an LNK
 * container (DOA3's newer stages: "LNK\0", "0100", count, 0x10, offsets from
 * the file's start), section k being out_src[k]: an input section as it is
 * (>= 0) or area -1 - out_src[k]'s ground in DOA3's form {grid, wall
 * vertices (x, z), wall definitions, end}. */
#define CUT 0xFFu   /* wall type: cut where its height crosses LOW_WALL_TOP into 0x14 (low) and 10 (full) */
#define RAIL 0xFDu  /* a fall-over wall (0x14), cut the same way into 0xD (a low rail: DOA3's half wall, d2s_low_rail) and 0x18 (full) */
typedef struct { uint8_t from, to; } Map;
typedef struct {
    uint32_t va, len;            /* the ground setup (DOA2.xbe) */
    uint8_t block;               /* 0 Ground::Data, 1 Ground::OtherData */
    uint8_t in_sec, in_sub;      /* where its ground table is in DOA2U's dat */
    Map walls[8], floors[6];     /* DOA2U -> DOA3 (unlisted values kept) */
} AreaDef;
typedef struct {
    D2SStageInfo info;
    const char *afs_xpr, *afs_dat, *afs_env;
    AreaDef area[D2S_AREAS];
    uint8_t out_n;
    int8_t out_src[D2S_SECTIONS];
    uint8_t nsurf;
    int8_t surf[D2S_STEP_SURFACES];   /* DOA2U's footstep surfaces on the stage */
} StageDef;
/* a map's end. Never list { 0, 0 } as an entry ("0 stays 0", which an
 * unlisted value does anyway): map_value stops there. Downtown, Island,
 * Miyama and Ray House began their floor maps with it, so none of their
 * floor values were mapped (2026-12-12: Island's shore 8 and outside 15
 * reached DOA3 as "outside" cells, a wall hit under every bone over them) */
#define END { 0, 0 }
static const StageDef k_stage[D2S_COUNT] = {
    /* Yozakura: STAGE_ID_YOZAKURA 0x30, datahdd.afs 186 / 187, one setup
     * (0x140FA0) for both grounds, both in dat section 0; walls: 16 no splat,
     * 18 full, 23 the bridge (rails 1.1, posts 1.8-1.9) cut at 1.2; floor 8
     * (the paving) plain ground, 15 outside (docs/YOZAKURA_PORT.md) */
    { { "YOZAKURA", 0x58, 0x30, "@2stgNC.xpr", "@2sNC_dat.bin", "@2envNC.wva", 1 },
      "stage_NC.xpr", "sNC_dat.bin", "env_NC.wva",
      { { 0x140FA0u, 0x170u, 0, 0, 0, { { 16, 8 }, { 18, 10 }, { 23, CUT }, END }, { { 8, 0 }, { 15, 8 }, END } },
        { 0x140FA0u, 0x170u, 1, 0, 3, { { 16, 8 }, { 18, 10 }, { 23, 20 }, END }, { END } } },
      7, { -1, 1, 2, 3, 4, 5, -2 },
      3, { 0, 2, 5 } },
    /* Koku An: STAGE_ID_KOKU_AN 0x13, datahdd.afs 178 / 179, two areas
     * (SetupGround_KokuAnUpper 0x13F870 / ...Lower 0x13F950), each a dat
     * section of its own. Upper: 0x10 no splat, 0x12 full, 0x14 (the
     * walkway's paper panels over the courtyard, DOA2U's fall-over walls)
     * DOA3's 0x18, a full splat wall that can give the over-the-wall fall
     * (state 4, kokuan.c nk_fall_*), 0x16 (the open spaces between the
     * doors: a fighter knocked or thrown through the air passes, DOA2U's
     * ClassifyWallSplatOnWallHit 0x103E30 with FUN_001025d0) DOA3's 0xE,
     * the same pass-through wall (0xA8EC0 with FUN_000A6D90), 0x17 cut at
     * 1.2, 0x1A always low; lower:
     * 0x17 cut, 0x1A low; floor 15 outside; the lower area's 5 / 6 (the
     * courtyard's snow) DOA3's material 6: DOA2U slips a hit fighter on 5,
     * 6 and 9 (0x104AE0 from DecideHitReaction: moves 0x32-0x8F + 0x5E),
     * DOA3 on 6 (0xA9AD0 from 0xB75C0: 0x4032-0x4097 + 0x66). Footsteps
     * and body falls keep reading DOA2U's 5 / 6. docs/KOKUAN_PORT.md */
    { { "KOKUAN", 0x57, 0x13, "@2stgNK.xpr", "@2sNK_dat.bin", "@2envNK.wva", 2 },
      "stage_NK.xpr", "sNK_dat.bin", "env_NK.wva",
      { { 0x13F870u, 0xE0u, 0, 0, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x14, RAIL }, { 0x16, 0x0E }, { 0x17, CUT }, { 0x1A, 0x14 }, END },
          { { 15, 8 }, END } },
        { 0x13F950u, 0xE0u, 0, 1, 0, { { 0x17, CUT }, { 0x1A, 0x14 }, END }, { { 5, 6 }, { 6, 6 }, { 15, 8 }, END } } },
      4, { -1, -2, 2, 3 },
      3, { 0, 1, 8 } },
    /* The nine stages of the shared-core pass (docs/<STAGE>_PORT.md). The
     * ground setups' lengths are their Ghidra bodies; out_src keeps DOA2U's
     * section numbers where it can (the ground in its own place), so a
     * stage file reads the converted dat's section k as DOA2U's section k.
     * Wall / floor maps as the port docs give them; a stage agent may change
     * its own row. */
    /* Aquarium 0x36 (Tag only in DOA2U): Aquarium_InitGroundData 0x1438B0 (XORPS, MOV r,imm, MOV [m],EAX) */
    { { "AQUARIUM", 0x4E, 0x36, "@2stgSEA.xpr", "@2sSEA_dat.bin", "@2envSEA.wva", 1 },
      "stage_SEA.xpr", "sSEA_dat.bin", "env_SEA.wva",
      { { 0x1438B0u, 0xBCu, 0, 0, 0, { { 0x12, 10 }, { 0x1A, 0x14 }, END }, { { 1, 0 }, { 4, 0 }, { 15, 8 }, END } } },
      20, { -1, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19 },
      1, { 0 } },
    /* Biolab 0x18: SetupGround_Biolab 0x1417E0 sets both blocks; the other
     * ground (Ground::OtherData, section 0 entry 3) is area 1's slot, kept as
     * LNK section 2 (biolab.c uses it; info.areas stays 1) */
    { { "BIOLAB", 0x4F, 0x18, "@2stgBL.xpr", "@2sBL_dat.bin", "@2envBL.wva", 1 },
      "stage_BL.xpr", "sBL_dat.bin", "env_BL.wva",
      { { 0x1417E0u, 0x171u, 0, 0, 0, { { 0x12, 10 }, { 0x14, CUT }, { 0x1F, CUT }, { 0x1A, 0x14 }, END }, { { 8, 0 }, { 15, 8 }, END } },
        { 0x1417E0u, 0x171u, 1, 0, 3, { { 0x12, 10 }, { 0x14, CUT }, { 0x1F, CUT }, { 0x1A, 0x14 }, END }, { { 8, 0 }, { 15, 8 }, END } } },
      3, { -1, 1, -2 },
      3, { 0, 3, 4 } },
    /* Burai Zenin 0x29: SetupGround_BuraiZenin 0x13F350 */
    { { "BURAIZENIN", 0x50, 0x29, "@2stgTE.xpr", "@2sTE_dat.bin", "@2envTE.wva", 1 },
      "stage_TE.xpr", "sTE_dat.bin", "env_TE.wva",
      { { 0x13F350u, 0xD6u, 0, 0, 0, { { 0x12, 10 }, { 0x17, CUT }, { 0x1A, 0x14 }, END }, { { 6, 6 }, { 9, 6 }, { 15, 8 }, END } } },
      2, { -1, 1 },
      2, { 0, 5 } },
    /* Cyclotron 0x38: Cyclotron_SetupGround 0x143A40 */
    { { "CYCLOTRON", 0x51, 0x38, "@2stgSP.xpr", "@2sSP_dat.bin", "@2envSP.wva", 1 },
      "stage_SP.xpr", "sSP_dat.bin", "env_SP.wva",
      { { 0x143A40u, 0xC1u, 0, 0, 0, { { 0x14, 0x0C }, END }, { { 15, 8 }, END } } },
      2, { -1, 1 },   /* sSP_dat.bin has two sections (CYCLOTRON_PORT.md said four) */
      1, { 0 } },
    /* Danger Zone 0x09: 0x140ED0; sections 1-9 as they are (10 is Survival's) */
    { { "DANGERZONE", 0x52, 0x09, "@2stgDS1.xpr", "@2sDS1_dat.bin", "@2envDS.wva", 1 },
      "stage_DS1.xpr", "sDS1_dat.bin", "env_DS.wva",
      { { 0x140ED0u, 0xC1u, 0, 0, 0, { { 0x14, 0x0C }, { 0x12, 0x0A }, END }, { { 15, 8 }, END } } },
      10, { -1, 1, 2, 3, 4, 5, 6, 7, 8, 9 },
      1, { 4 } },
    /* Downtown 0x37: Downtown_SetupFloorAndWalls 0x1434C0, its ground in
     * section 3 (section 6 dropped) */
    { { "DOWNTOWN", 0x53, 0x37, "@2stgDT.xpr", "@2sDT_dat.bin", "@2envDT.wva", 1 },
      "stage_DT.xpr", "sDT_dat.bin", "env_DT.wva",
      { { 0x1434C0u, 0xC2u, 0, 3, 0, { { 0x12, 0x0A }, { 0x1F, 0x0A }, END }, { { 8, 0 }, { 15, 8 }, END } } },
      6, { 0, 1, 2, -1, 4, 5 },
      1, { 0 } },
    /* Island 0x31: 0x141960, its ground in section 1 */
    { { "ISLAND", 0x54, 0x31, "@2stgBC.xpr", "@2sBC_dat.bin", "@2envBC.wva", 1 },
      "stage_BC.xpr", "sBC_dat.bin", "env_BC.wva",
      { { 0x141960u, 0xD7u, 0, 1, 0, { { 0x10, 8 }, { 0x1C, 8 }, END }, { { 6, 6 }, { 8, 0 }, { 15, 8 }, END } } },
      3, { 0, -1, 2 },
      3, { 0, 6, 10 } },
    /* Miyama 0x12 (dark; the seasons 0x3F-0x41 share the dat, MIYAMA_PORT.md):
     * SetupGround_Miyama 0x13FA30 */
    { { "MIYAMA", 0x55, 0x12, "@2stgMI.xpr", "@2sMI_dat.bin", "@2envMI.wva", 1 },
      "stage_MI.xpr", "sMI_dat.bin", "env_MI.wva",
      { { 0x13FA30u, 0xD6u, 0, 0, 0, { { 0x10, 8 }, { 0x17, CUT }, { 0x1A, 0x14 }, { 0x1F, 0x14 }, END }, { { 8, 0 }, { 15, 8 }, END } } },
      2, { -1, 1 },
      2, { 5, 8 } },   /* rollback.487: 8 winter's snow (MIYAMA_PORT.md: its second body-fall sound, game SE 84) */
    /* Ray House 0x33: SetupGround_RayHouse 0x1437F0 (0x14 -> 10 here, which
     * ground_out's danger-group rule turns into DOA3's danger wall 0xC,
     * 2026-12-20) */
    { { "RAYHOUSE", 0x56, 0x33, "@2stgLT.xpr", "@2sLT_dat.bin", "@2envLT.wva", 1 },
      "stage_LT.xpr", "sLT_dat.bin", "env_LT.wva",
      { { 0x1437F0u, 0xBCu, 0, 0, 0, { { 0x14, 10 }, { 0x1A, 0x14 }, END }, { { 15, 8 }, END } } },
      7, { -1, 1, 2, 3, 4, 5, 6 },
      1, { 0 } },
    /* The remaining stages: placeholders (identity, files) for the stage
     * agents to fill in (areas, ground setups, maps, sections, surfaces).
     * Each stage agent owns its own rows. */
    /* Shrine  0x32 (SHRINE): docs/SHRINE_PORT.md. Three areas
     * (Shrine_InitGroundTop 0x141A40 / ...Stairs 0x141BC0 / ...Bottom
     * 0x141CA0), dat sections 0-2; the other ground (section 0 entry 3) kept
     * as LNK 8 (area slot 3, not handed to DOA3); 3-7 as they are (3-6 the
     * river's surface simulation, 7 the PVX occluders, read by index).
     * Walls: 0x17 / 0x1F cut at 1.2, 0x1A low, 0x12 full, 0x21 (the stair
     * head) DOA3's pass-through 0xE, 0x10 no splat; floor 15 -> 8; the
     * stair's 6 / 7 (its foot) plain for DOA3, read as DOA2U's by shrine.c.
     * Area 1 keeps its height scale (128). */
    { { "SHRINE", 0x59, 0x32, "@2stgFC.xpr", "@2sFC_dat.bin", "@2envFC.wva", 3 },
      "stage_FC.xpr", "sFC_dat.bin", "env_FC.wva",
      { { 0x141A40u, 0x171u, 0, 0, 0, { { 0x17, CUT }, { 0x1A, 0x14 }, { 0x12, 0x0A }, { 0x21, 0x0E }, { 0x1F, CUT }, END }, { { 15, 8 }, END } },
        { 0x141BC0u, 0xD7u, 0, 1, 0, { { 0x10, 8 }, END }, { { 6, 0 }, { 7, 0 }, { 15, 8 }, END } },
        { 0x141CA0u, 0xD7u, 0, 2, 0, { { 0x10, 8 }, { 0x17, CUT }, { 0x1A, 0x14 }, { 0x1F, CUT }, END }, { { 15, 8 }, END } },
        { 0x141A40u, 0x171u, 1, 0, 3, { END }, { { 15, 8 }, END } } },
      9, { -1, -2, -3, 3, 4, 5, 6, 7, -4 },
      1, { 2 } },
    /* Safari  0x34 (SAFARI): docs/SAFARI_PORT.md */
    /* Safari_CreateGroundArea0-3 0x1428E0 / 0x1429B0 / 0x142A90 / 0x142B70,
     * dat sections 0-3; 4-12 kept (surface sims 4-7 / 9-12, occluders 8);
     * 0x16 / 0x21 the outcrop's open edges -> 0xE; 15 outside -> 8 */
    { { "SAFARI", 0x5A, 0x34, "@2stgSV.xpr", "@2sSV_dat.bin", "@2envSV.wva", 4 },
      "stage_SV.xpr", "sSV_dat.bin", "env_SV.wva",
      { { 0x1428E0u, 0xCEu, 0, 0, 0, { { 0x10, 8 }, { 0x16, 0x0E }, { 0x21, 0x0E }, { 0x1F, CUT }, END }, { { 15, 8 }, END } },
        { 0x1429B0u, 0xD4u, 0, 1, 0, { { 0x10, 8 }, END }, { { 7, 0 }, { 15, 8 }, END } },
        { 0x142A90u, 0xD7u, 0, 2, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x17, CUT }, { 0x1F, CUT }, END }, { { 15, 8 }, END } },
        { 0x142B70u, 0xD7u, 0, 3, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x17, CUT }, { 0x1F, CUT }, END }, { { 15, 8 }, END } } },
      13, { -1, -2, -3, -4, 4, 5, 6, 7, 8, 9, 10, 11, 12 },
      2, { 5, 6 } },
    /* Prairie  0x1F (PRAIRIE): docs/PRAIRIE_PORT.md */
    /* rollback.489: six areas (Prairie_ApplyGroundArea0-5 0x141120 + k *
     * 0xE0, area k = dat section k; areas 3-5 height scale 512, the core's
     * per-area scale); sections 6 (apv) / 7 (PVX) kept. PRAIRIE_PORT.md 3.4 /
     * 3.5: 0x16 / 0x21 the pass-through edges and the fall-throw ledge ->
     * 0xE, 0x10 / 0x1C no splat, 0x1A low, 0x17 cut; floors 8 (grass) and the
     * slopes' feet 6 / 7 plain for DOA3 (s_floor2u keeps DOA2U's), 15 -> 8 */
    { { "PRAIRIE", 0x5B, 0x1F, "@2stgPR.xpr", "@2sPR_dat.bin", "@2envPR.wva", 6 },
      "stage_PR.xpr", "sPR_dat.bin", "env_PR.wva",
      { { 0x141120u, 0xD6u, 0, 0, 0, { { 0x16, 0x0E }, { 0x21, 0x0E }, { 0x10, 8 }, { 0x1A, 0x14 }, { 0x17, CUT }, { 0x1C, 8 }, END },
          { { 8, 0 }, { 15, 8 }, { 6, 0 }, { 7, 0 }, END } },
        { 0x141200u, 0xD7u, 0, 1, 0, { { 0x16, 0x0E }, { 0x21, 0x0E }, { 0x10, 8 }, { 0x1A, 0x14 }, { 0x17, CUT }, { 0x1C, 8 }, END },
          { { 8, 0 }, { 15, 8 }, { 6, 0 }, { 7, 0 }, END } },
        { 0x1412E0u, 0xD7u, 0, 2, 0, { { 0x16, 0x0E }, { 0x21, 0x0E }, { 0x10, 8 }, { 0x1A, 0x14 }, { 0x17, CUT }, { 0x1C, 8 }, END },
          { { 8, 0 }, { 15, 8 }, { 6, 0 }, { 7, 0 }, END } },
        { 0x1413C0u, 0xD7u, 0, 3, 0, { { 0x16, 0x0E }, { 0x21, 0x0E }, { 0x10, 8 }, { 0x1A, 0x14 }, { 0x17, CUT }, { 0x1C, 8 }, END },
          { { 8, 0 }, { 15, 8 }, { 6, 0 }, { 7, 0 }, END } },
        { 0x1414A0u, 0xD7u, 0, 4, 0, { { 0x16, 0x0E }, { 0x21, 0x0E }, { 0x10, 8 }, { 0x1A, 0x14 }, { 0x17, CUT }, { 0x1C, 8 }, END },
          { { 8, 0 }, { 15, 8 }, { 6, 0 }, { 7, 0 }, END } },
        { 0x141580u, 0xD7u, 0, 5, 0, { { 0x16, 0x0E }, { 0x21, 0x0E }, { 0x10, 8 }, { 0x1A, 0x14 }, { 0x17, CUT }, { 0x1C, 8 }, END },
          { { 8, 0 }, { 15, 8 }, { 6, 0 }, { 7, 0 }, END } } },
      8, { -1, -2, -3, -4, -5, -6, 6, 7 },
      2, { 5, 9 } },
    /* Great Wall  0x35 (GREATWALL): docs/GREATWALL_PORT.md 3. rollback.489:
     * nine areas (GreatWall_ApplyGroundArea0-8 0x142C50..0x143340, area k =
     * dat section k; scales 256 / 512 / 204.8 on the stairs and area 6);
     * sections 9 (break records) / 10 (fade boxes) kept. Area 8's raised
     * ground (Ground::OtherData) has no slot left (D2S_AREAS 9): not served
     * yet. Walls per 3.5; floors 15 -> 8, 6 -> 0, 7 kept (DOA3's same
     * floor-7 slam rule). */
    { { "GREATWALL", 0x5C, 0x35, "@2stgLC.xpr", "@2sLC_dat.bin", "@2envLC.wva", 9 },
      "stage_LC.xpr", "sLC_dat.bin", "env_LC.wva",
      { { 0x142C50u, 0xC9u, 0, 0, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x16, 0x0E }, { 0x17, CUT }, { 0x1A, 0x14 }, { 0x1F, CUT }, { 0x21, 0x0E }, END },
          { { 15, 8 }, { 6, 0 }, END } },
        { 0x142D20u, 0xD4u, 0, 1, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x16, 0x0E }, { 0x17, CUT }, { 0x1A, 0x14 }, { 0x1F, CUT }, { 0x21, 0x0E }, END },
          { { 15, 8 }, { 6, 0 }, END } },
        { 0x142E00u, 0xD7u, 0, 2, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x16, 0x0E }, { 0x17, CUT }, { 0x1A, 0x14 }, { 0x1F, CUT }, { 0x21, 0x0E }, END },
          { { 15, 8 }, { 6, 0 }, END } },
        { 0x142EE0u, 0xD7u, 0, 3, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x16, 0x0E }, { 0x17, CUT }, { 0x1A, 0x14 }, { 0x1F, CUT }, { 0x21, 0x0E }, END },
          { { 15, 8 }, { 6, 0 }, END } },
        { 0x142FC0u, 0xD7u, 0, 4, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x16, 0x0E }, { 0x17, CUT }, { 0x1A, 0x14 }, { 0x1F, CUT }, { 0x21, 0x0E }, END },
          { { 15, 8 }, { 6, 0 }, END } },
        { 0x1430A0u, 0xD7u, 0, 5, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x16, 0x0E }, { 0x17, CUT }, { 0x1A, 0x14 }, { 0x1F, CUT }, { 0x21, 0x0E }, END },
          { { 15, 8 }, { 6, 0 }, END } },
        { 0x143180u, 0xD7u, 0, 6, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x16, 0x0E }, { 0x17, CUT }, { 0x1A, 0x14 }, { 0x1F, CUT }, { 0x21, 0x0E }, END },
          { { 15, 8 }, { 6, 0 }, END } },
        { 0x143260u, 0xD7u, 0, 7, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x16, 0x0E }, { 0x17, CUT }, { 0x1A, 0x14 }, { 0x1F, CUT }, { 0x21, 0x0E }, END },
          { { 15, 8 }, { 6, 0 }, END } },
        { 0x143340u, 0x172u, 0, 8, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x16, 0x0E }, { 0x17, CUT }, { 0x1A, 0x14 }, { 0x1F, CUT }, { 0x21, 0x0E }, END },
          { { 15, 8 }, { 6, 0 }, END } } },
      11, { -1, -2, -3, -4, -5, -6, -7, -8, -9, 9, 10 },
      1, { 0 } },
    /* Suspension Bridge  0x39 (SUSPBRIDGE): docs/SUSPENSIONBRIDGE_PORT.md */
    { { "SUSPBRIDGE", 0x5D, 0x39, "@2stgSB.xpr", "@2sSB_dat.bin", "@2envSB.wva", 5 },
      "stage_SB.xpr", "sSB_dat.bin", "env_SB.wva",
      { /* 0 the bridge (its ground rewritten live: suspbridge.c), 1 the ledge, 2 the slope, 3 the riverbank, 4 the riverbed (T9 only) */
        { 0x142480u, 0xE0u, 0, 0, 0, { { 0x14, 0x0D }, { 0x16, 0x0E }, END }, { { 15, 8 }, END } },   /* DOA2U gives these rails 1.0 (0x1473E0): low */
        { 0x142560u, 0xE0u, 0, 1, 0, { { 0x12, 10 }, { 0x17, CUT }, { 0x1F, CUT }, { 0x21, 0x0E }, END }, { { 15, 8 }, END } },
        { 0x142640u, 0xE0u, 0, 2, 0, { { 0x10, 8 }, END }, { { 6, 0 }, { 7, 0 }, END } },
        { 0x142720u, 0xE0u, 0, 3, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x17, CUT }, END }, { END } },
        { 0x142800u, 0xE0u, 0, 4, 0, { { 0x12, 10 }, END }, { { 5, 0 }, END } } },
      9, { -1, -2, -3, -4, -5, 5, 6, 7, 8 },
      2, { 0xC, 5 } },
    /* Crimson the top 0x08 (CRIMSON): docs/CRIMSON_PORT.md 2.1 / 2.2. Three
     * areas (0x13FBB0 the terrace, 0x13FE10 / 0x13FC90 the courtyard whole /
     * with the pair broken), each its own dat section (1-3, as DOA2U's);
     * areas 1 / 2 also set Ground::OtherData (block 1, sub 3: the platform
     * at 4.15), kept as area slots 3 / 4 (LNK 5 / 6). Walls: 0x14 (the north
     * rail and the south side, DOA2U's fall-over walls) DOA3's 0x18 whole, as
     * Koku An's walkway (DOA2U's IsFallOverWallType gives state 4 at any
     * height); 0x17 cut at 1.2; 0x1A low; 0x10 no splat; 0x12 / 0x1F full.
     * Floors: 4 / 8 plain (footsteps read DOA2U's 8), 6 water, 15 outside;
     * the platform's 10 / 13 plain. Lower tier 0x5F. */
    { { "CRIMSON", 0x5E, 0x08, "@2stgKL1.xpr", "@2sKL1_dat.bin", "@2envKL.wva", 3, 0x5F },
      "stage_KL1.xpr", "sKL1_dat.bin", "env_KL.wva",
      { { 0x13FBB0u, 0xD7u, 0, 1, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x14, RAIL }, { 0x17, CUT }, { 0x1A, 0x14 }, { 0x1F, 10 }, END },
          { { 4, 0 }, { 8, 0 }, { 15, 8 }, END } },
        { 0x13FE10u, 0x172u, 0, 2, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x1A, 0x14 }, { 0x1F, 10 }, END }, { { 6, 6 }, { 15, 8 }, END } },
        { 0x13FC90u, 0x172u, 0, 3, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x1A, 0x14 }, { 0x1F, 10 }, END }, { { 6, 6 }, { 15, 8 }, END } },
        { 0x13FE10u, 0x172u, 1, 2, 3, { END }, { { 10, 0 }, { 13, 0 }, { 15, 8 }, END } },
        { 0x13FC90u, 0x172u, 1, 3, 3, { END }, { { 10, 0 }, { 13, 0 }, { 15, 8 }, END } } },
      7, { 0, -1, -2, -3, 4, -4, -5 },
      3, { 0, 3, 4 } },
    /* Crimson the lower stage 0x21 (CRIMSON2): docs/CRIMSON_PORT.md. Two
     * areas (Crimson::SetupCrimsonLower0 0x13FF90, 0x140070), dat sections 1
     * / 2; sections 3 (the morph block), 4 (PVX), 5 / 6 (tracks) as they are.
     * 0x14 walls all over 1.2 (full), 0x17 cut, 0x1A low. */
    { { "CRIMSON2", 0x5F, 0x21, "@2stgKL2.xpr", "@2sKL2_dat.bin", "@2envKL.wva", 2 },
      "stage_KL2.xpr", "sKL2_dat.bin", "env_KL.wva",
      { { 0x13FF90u, 0xD7u, 0, 1, 0, { { 0x12, 10 }, { 0x14, 10 }, { 0x17, CUT }, { 0x1A, 0x14 }, { 0x1F, 10 }, END }, { { 15, 8 }, END } },
        { 0x140070u, 0xD7u, 0, 2, 0, { { 0x12, 10 }, { 0x14, 10 }, { 0x17, CUT }, { 0x1A, 0x14 }, { 0x1F, 10 }, END }, { { 15, 8 }, END } } },
      7, { 0, -1, -2, 3, 4, 5, 6 },
      1, { 0 } },
    /* Demon's Church the upper tier 0x0C (DEMONSCHURCH): docs/DEMONSCHURCH_PORT.md */
    { { "DEMONSCHURCH", 0x60, 0x0C, "@2stgSN.xpr", "@2sSN_dat.bin", "@2envSN.wva", 1, 0x61 },
      "stage_SN.xpr", "sSN_dat.bin", "env_SN.wva",
      { { 0x13F190u, 0xD6u, 0, 0, 0, { { 0x12, 10 }, { 0x14, RAIL }, { 0x17, CUT }, { 0x1F, CUT }, END }, { { 15, 8 }, END } } },
      3, { -1, 1, 2 },
      2, { 4, 0 } },
    /* Demon's Church the lower tier 0x0D (DEMONSCHURCH2): docs/DEMONSCHURCH_PORT.md */
    { { "DEMONSCHURCH2", 0x61, 0x0D, "@2stgSN2.xpr", "@2sSN2_dat.bin", "@2envSN.wva", 1 },
      "stage_SN2.xpr", "sSN2_dat.bin", "env_SN.wva",
      { { 0x13F270u, 0xD6u, 0, 0, 0, { { 0x12, 10 }, { 0x17, CUT }, { 0x1F, 10 }, END }, { { 15, 8 }, END } } },
      3, { -1, 1, 2 },
      2, { 4, 0 } },
    /* Dragon Hill the upper tier 0x15 (DRAGONHILL): STAGE_ID_DRAGON_HILL_UPPER,
     * datahdd.afs 172 / 173, seven areas (SubStageID = TransitionID), the
     * setups CreateGround_DragonHillUpperArea0..6 (0x140150 + a * 0xE0),
     * dat sections 2-8; areas 3 / 5 (the stairs) HeightScaleFactor 256.
     * Walls as Koku An's upper: 0x10 no splat, 0x12 full, 0x14 the fences
     * over the drops (DOA3's 0x18: the over-the-wall fall), 0x16 open edges
     * (DOA3's pass-through 0xE), 0x17 / 0x1F cut at 1.2, 0x1A low. Floors:
     * 15 outside (DOA3's 8, the stage fall); 6 / 7 the stair bottoms and the
     * shaft's floor, plain ground (dragonhill.c dh_stairs). areas 9: the
     * core copies that many ExtraInfo rows (TransitionIDs 7 / 8, the lower
     * tier's, are rows 7 / 8; see docs/DRAGONHILL_PORT.md "Core changes
     * needed"); grounds stop at area 6. docs/DRAGONHILL_PORT.md */
    { { "DRAGONHILL", 0x62, 0x15, "@2stgPO.xpr", "@2sPO_dat.bin", "@2envPO.wva", 9, 0x63 },
      "stage_PO.xpr", "sPO_dat.bin", "env_PO.wva",
      { { 0x140150u, 0xE0u, 0, 2, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x14, RAIL }, { 0x16, 0x0E }, { 0x17, CUT }, { 0x1A, 0x14 }, { 0x1F, CUT }, END },
          { { 15, 8 }, END } },
        { 0x140230u, 0xE0u, 0, 3, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x14, RAIL }, { 0x16, 0x0E }, { 0x17, CUT }, { 0x1A, 0x14 }, { 0x1F, CUT }, END },
          { { 15, 8 }, END } },
        { 0x140310u, 0xE0u, 0, 4, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x14, RAIL }, { 0x16, 0x0E }, { 0x17, CUT }, { 0x1A, 0x14 }, { 0x1F, CUT }, END },
          { { 7, 0 }, { 15, 8 }, END } },
        { 0x1403F0u, 0xE0u, 0, 5, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x14, RAIL }, { 0x16, 0x0E }, { 0x17, CUT }, { 0x1A, 0x14 }, { 0x1F, CUT }, END },
          { { 6, 0 }, { 7, 0 }, { 15, 8 }, END } },
        { 0x1404D0u, 0xE0u, 0, 6, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x14, RAIL }, { 0x16, 0x0E }, { 0x17, CUT }, { 0x1A, 0x14 }, { 0x1F, CUT }, END },
          { { 15, 8 }, END } },
        { 0x1405B0u, 0xE0u, 0, 7, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x14, RAIL }, { 0x16, 0x0E }, { 0x17, CUT }, { 0x1A, 0x14 }, { 0x1F, CUT }, END },
          { { 6, 0 }, { 7, 0 }, { 15, 8 }, END } },
        { 0x140690u, 0xE0u, 0, 8, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x14, RAIL }, { 0x16, 0x0E }, { 0x17, CUT }, { 0x1A, 0x14 }, { 0x1F, CUT }, END },
          { { 15, 8 }, END } } },
      9, { 0, 1, -1, -2, -3, -4, -5, -6, -7 },
      2, { 0, 3 } },
    /* Dragon Hill the lower tier 0x1E (DRAGONHILL2): STAGE_ID_DRAGON_HILL_LOWER,
     * datadvd.afs 212 / 213, one area (CreateGround_DragonHillLower 0x140770,
     * dat section 2), reached only by TransitionID 7 / 8; walls as the
     * upper's. docs/DRAGONHILL_PORT.md */
    { { "DRAGONHILL2", 0x63, 0x1E, "@2stgPO2.xpr", "@2sPO2_dat.bin", "@2envPO.wva", 1 },
      "stage_PO2.xpr", "sPO2_dat.bin", "env_PO.wva",
      { { 0x140770u, 0xE0u, 0, 2, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x14, RAIL }, { 0x16, 0x0E }, { 0x17, CUT }, { 0x1A, 0x14 }, { 0x1F, CUT }, END },
          { { 15, 8 }, END } } },
      3, { 0, 1, -1 },
      2, { 0, 3 } },
    /* White Storm the upper tier 0x00 (WHITESTORM): docs/WHITESTORM_PORT.md */
    /* rollback.489: WHITESTORM_PORT.md 3. Area 0 the peak (0x13EEF0), area 1
     * the ledge (0x13EFD0: scale 512, no walls, its count stored through
     * XOR ECX / MOV [m],ECX); dat sections 0 / 1, section 2 (PVX) kept.
     * Walls 0x16 / 0x21 -> 0xE (the open edge, the fall-throw cliff), 0x10
     * no splat, 0x12 full, 0x17 cut, 0x1A low; floor 6 snow (DOA3's 6 slips
     * too), the ledge's 7 plain (DOA3's 7 hurts), 15 -> 8. Footsteps snow. */
    { { "WHITESTORM", 0x64, 0x00, "@2stgGL1.xpr", "@2sGL1_dat.bin", "@2envGL.wva", 2, 0x65 },
      "stage_GL1.xpr", "sGL1_dat.bin", "env_GL.wva",
      { { 0x13EEF0u, 0xD6u, 0, 0, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x16, 0x0E }, { 0x17, CUT }, { 0x1A, 0x14 }, { 0x21, 0x0E }, END },
          { { 6, 6 }, { 15, 8 }, END } },
        { 0x13EFD0u, 0xD1u, 0, 1, 0, { END }, { { 7, 0 }, { 15, 8 }, END } } },
      3, { -1, -2, 2 },
      1, { 8 } },
    /* White Storm the lower tier 0x03 (WHITESTORM2): docs/WHITESTORM_PORT.md.
     * One ground (0x13F0B0, dat section 0), section 1 (PVX) kept; 0x1F cut,
     * floor 6 ice. */
    { { "WHITESTORM2", 0x65, 0x03, "@2stgGL2.xpr", "@2sGL2_dat.bin", "@2envGL.wva", 1 },
      "stage_GL2.xpr", "sGL2_dat.bin", "env_GL.wva",
      { { 0x13F0B0u, 0xD6u, 0, 0, 0, { { 0x1F, CUT }, END }, { { 6, 6 }, { 15, 8 }, END } } },
      2, { -1, 1 },
      1, { 0 } },
    /* Opera Burning Opera 0x0A (OPERA): docs/OPERA_PORT.md. rollback.489:
     * three areas (0x13F4F0 / 0x13F5D0 / 0x13F6B0, dat sections 0-2);
     * sections 3-5 kept (opera.c reads 4 / 5). */
    { { "OPERA", 0x66, 0x0A, "@2stgOH.xpr", "@2sOH_dat.bin", "@2envOH.wva", 3 },
      "stage_OH.xpr", "sOH_dat.bin", "env_OH.wva",
      { { 0x13F4F0u, 0xD1u, 0, 0, 0, { { 0x12, 10 }, { 0x16, 0x0E }, { 0x21, 0x0E }, { 0x1F, CUT }, END }, { { 15, 8 }, END } },
        { 0x13F5D0u, 0xD7u, 0, 1, 0, { { 0x10, 8 }, END }, { { 6, 6 }, { 7, 6 }, { 15, 8 }, END } },
        { 0x13F6B0u, 0xD7u, 0, 2, 0, { { 0x10, 8 }, { 0x17, CUT }, { 0x1A, 0x14 }, { 0x1F, CUT }, END }, { { 15, 8 }, END } } },
      6, { -1, -2, -3, 3, 4, 5 },
      1, { 0 } },
    /* Opera Opera (not burning) 0x0B (OPERA2): the same grounds; its dat
     * has one section fewer. */
    { { "OPERA2", 0x67, 0x0B, "@2stgOH2.xpr", "@2sOH2_dat.bin", "@2envOH.wva", 3 },
      "stage_OH2.xpr", "sOH2_dat.bin", "env_OH.wva",
      { { 0x13F4F0u, 0xD1u, 0, 0, 0, { { 0x12, 10 }, { 0x16, 0x0E }, { 0x21, 0x0E }, { 0x1F, CUT }, END }, { { 15, 8 }, END } },
        { 0x13F5D0u, 0xD7u, 0, 1, 0, { { 0x10, 8 }, END }, { { 6, 6 }, { 7, 6 }, { 15, 8 }, END } },
        { 0x13F6B0u, 0xD7u, 0, 2, 0, { { 0x10, 8 }, { 0x17, CUT }, { 0x1A, 0x14 }, { 0x1F, CUT }, END }, { { 15, 8 }, END } } },
      5, { -1, -2, -3, 3, 4 },
      1, { 0 } },
    /* Aerial Gardens the upper stage by day 0x0F (AERIAL): docs/AERIALGARDENS_PORT.md */
    { { "AERIAL", 0x68, 0x0F, "@2stgAG1D.xpr", "@2sAG1D_dat.bin", "@2envAG.wva", 2, 0x69 },
      "stage_AG1D.xpr", "sAG1D_dat.bin", "env_AG.wva",
      { { 0x140BD0u, 0x170u, 0, 0, 0, { { 0x12, 10 }, { 0x14, RAIL }, { 0x17, CUT }, { 0x1F, CUT }, END }, { { 8, 0 }, { 15, 8 }, END } },
        { 0x140850u, 0xD6u, 0, 1, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x16, 0x0E }, { 0x17, CUT }, { 0x1A, 0x14 }, END },
          { { 6, 6 }, { 8, 0 }, { 9, 6 }, { 15, 8 }, END } } },
      5, { -1, -2, 2, 3, 4 },
      4, { 0, 1, 5, 6 } },
    /* Aerial Gardens the lower stage by day 0x10 (AERIAL2): docs/AERIALGARDENS_PORT.md */
    { { "AERIAL2", 0x69, 0x10, "@2stgAG2.xpr", "@2sAG2_dat.bin", "@2envAG.wva", 2 },
      "stage_AG2.xpr", "sAG2_dat.bin", "env_AG.wva",
      { { 0x140AF0u, 0xD5u, 0, 0, 0, { { 0x12, 10 }, { 0x14, RAIL }, { 0x17, CUT }, { 0x22, 10 }, END }, { { 8, 0 }, { 15, 8 }, END } },
        { 0x140930u, 0xD6u, 0, 1, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x14, RAIL }, { 0x16, 0x0E }, { 0x17, CUT }, { 0x1A, 0x14 }, END },
          { { 6, 6 }, { 8, 0 }, { 9, 6 }, { 15, 8 }, END } } },
      10, { -1, -2, 2, 3, 4, 5, 6, 7, 8, 9 },
      3, { 0, 5, 6 } },
    /* Aerial Gardens the upper stage by night 0x01 (AERIALN): docs/AERIALGARDENS_PORT.md */
    { { "AERIALN", 0x6A, 0x01, "@2stgAG1N.xpr", "@2sAG1N_dat.bin", "@2envAG.wva", 2, 0x6B },
      "stage_AG1N.xpr", "sAG1N_dat.bin", "env_AG.wva",
      { { 0x140BD0u, 0x170u, 0, 0, 0, { { 0x12, 10 }, { 0x14, RAIL }, { 0x17, CUT }, { 0x1F, CUT }, END }, { { 8, 0 }, { 15, 8 }, END } },
        { 0x140850u, 0xD6u, 0, 1, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x16, 0x0E }, { 0x17, CUT }, { 0x1A, 0x14 }, END },
          { { 6, 6 }, { 8, 0 }, { 9, 6 }, { 15, 8 }, END } } },
      5, { -1, -2, 2, 3, 4 },
      4, { 0, 1, 5, 6 } },
    /* Aerial Gardens the lower stage by night 0x1A (AERIALN2): docs/AERIALGARDENS_PORT.md */
    { { "AERIALN2", 0x6B, 0x1A, "@2stgAG2N.xpr", "@2sAG2N_dat.bin", "@2envAG.wva", 2 },
      "stage_AG2N.xpr", "sAG2N_dat.bin", "env_AG.wva",
      { { 0x140AF0u, 0xD5u, 0, 0, 0, { { 0x12, 10 }, { 0x14, RAIL }, { 0x17, CUT }, { 0x22, 10 }, END }, { { 8, 0 }, { 15, 8 }, END } },
        { 0x140930u, 0xD6u, 0, 1, 0, { { 0x10, 8 }, { 0x12, 10 }, { 0x14, RAIL }, { 0x16, 0x0E }, { 0x17, CUT }, { 0x1A, 0x14 }, END },
          { { 6, 6 }, { 8, 0 }, { 9, 6 }, { 15, 8 }, END } } },
      10, { -1, -2, 2, 3, 4, 5, 6, 7, 8, 9 },
      3, { 0, 5, 6 } },
};
#undef END

const D2SStageInfo *doa2u_stage_info(int s) { return s >= 0 && s < D2S_COUNT ? &k_stage[s].info : NULL; }
int doa2u_stage_find(unsigned doa3_id)
{
    int s;
    for (s = 0; s < D2S_COUNT; s++) if (k_stage[s].info.doa3_id == doa3_id) return s;
    return -1;
}
int doa2u_stage_area_section(int s, int area)
{
    int k;
    if (s < 0 || s >= D2S_COUNT) return -1;
    for (k = 0; k < k_stage[s].out_n; k++) if (k_stage[s].out_src[k] == -1 - area) return k;
    return -1;
}

static D2SGround s_ground[D2S_COUNT][D2S_AREAS];
static int s_ground_ok[D2S_COUNT];   /* 0 unread, 1 read, -1 failed */
/* A straight-line replay of DOA2.xbe code that stores constants (the
 * ground setups, static initialisers): the forms below are decoded, any
 * other byte is stepped over (the setups hold little else). A load from an
 * address stored earlier in the same run reads the stored value. */
typedef struct { uint32_t at[512], v[512]; int n; } Stores;
static void stores_put(void *ctx, uint32_t va, uint32_t value)
{
    Stores *st = (Stores *)ctx;
    if (st->n < 512) { st->at[st->n] = va; st->v[st->n] = value; st->n++; }
}
static uint32_t replay_load(const Stores *st, uint32_t a)
{
    int i;
    if (st) for (i = st->n - 1; i >= 0; i--) if (st->at[i] == a) return st->v[i];
    return doa2u_xbe_u32(a);
}
static int replay_run(uint32_t va, uint32_t len, void (*store)(void *ctx, uint32_t va, uint32_t value), void *ctx, const Stores *mem)
{
    const uint8_t *b = (const uint8_t *)doa2u_xbe_at(va, len);
    uint32_t xmm[8] = { 0 }, gpr[8] = { 0 }, i;
    if (!b) return 0;
    for (i = 0; i < len; ) {
        uint32_t left = len - i;
        if (left >= 8 && b[i] == 0xF3 && b[i + 1] == 0x0F && (b[i + 2] == 0x10 || b[i + 2] == 0x11) && (b[i + 3] & 0xC7) == 0x05) {
            uint32_t r = (b[i + 3] >> 3) & 7, a = rd32(b + i + 4);          /* MOVSS xmm,[m] / MOVSS [m],xmm */
            if (b[i + 2] == 0x10) xmm[r] = replay_load(mem, a);
            else store(ctx, a, xmm[r]);
            i += 8;
        } else if (left >= 3 && b[i] == 0x0F && b[i + 1] == 0x57 && (b[i + 2] & 0xC0) == 0xC0 && ((b[i + 2] >> 3) & 7) == (b[i + 2] & 7)) {
            xmm[b[i + 2] & 7] = 0; i += 3;                                    /* XORPS x,x */
        } else if (left >= 10 && b[i] == 0xC7 && b[i + 1] == 0x05) {
            store(ctx, rd32(b + i + 2), rd32(b + i + 6)); i += 10;            /* MOV [m],imm32 */
        } else if (left >= 5 && b[i] >= 0xB8 && b[i] <= 0xBF) {
            gpr[b[i] - 0xB8] = rd32(b + i + 1); i += 5;                       /* MOV r32,imm32 */
        } else if (left >= 5 && b[i] == 0xA3) {
            store(ctx, rd32(b + i + 1), gpr[0]); i += 5;                      /* MOV [moffs32],EAX */
        } else if (left >= 5 && b[i] == 0xA1) {
            gpr[0] = replay_load(mem, rd32(b + i + 1)); i += 5;               /* MOV EAX,[moffs32] */
        } else if (left >= 6 && (b[i] == 0x89 || b[i] == 0x8B) && (b[i + 1] & 0xC7) == 0x05) {
            uint32_t r = (b[i + 1] >> 3) & 7, a = rd32(b + i + 2);          /* MOV [m],r32 / MOV r32,[m] */
            if (b[i] == 0x89) store(ctx, a, gpr[r]); else gpr[r] = replay_load(mem, a);
            i += 6;
        } else if (left >= 2 && (b[i] == 0x31 || b[i] == 0x33) && (b[i + 1] & 0xC0) == 0xC0 && ((b[i + 1] >> 3) & 7) == (b[i + 1] & 7)) {
            gpr[b[i + 1] & 7] = 0; i += 2;                                    /* XOR r,r */
        } else if (b[i] == 0xC3 && i + 1 == len) break;
        else i++;
    }
    return 1;
}
int doa2u_xbe_replay(uint32_t va, uint32_t len, void (*store)(void *ctx, uint32_t va, uint32_t value), void *ctx)
{
    static Stores st;   /* loads see the run's own stores */
    st.n = 0;
    if (!replay_run(va, len, stores_put, &st, NULL)) return 0;
    { int i; for (i = 0; i < st.n; i++) store(ctx, st.at[i], st.v[i]); }
    return 1;
}
static int replay_ground(uint32_t va, uint32_t len, int block, D2SGround *g)
{
    static const uint32_t k_block[2] = { 0xE0D690u, 0xE0D668u }, k_walls[2] = { 0xE0D65Cu, 0xE0D6FCu };
    static Stores st;
    uint32_t i, f, v[9], have = 0, walls = 0, wf = 0;
    st.n = 0;
    if (!replay_run(va, len, stores_put, &st, &st)) return 0;
    for (f = 0; f < 9; f++)
        for (i = 0; i < (uint32_t)st.n; i++) if (st.at[i] == k_block[block] + f * 4u) { v[f] = st.v[i]; have |= 1u << f; }
    for (i = 0; i < (uint32_t)st.n; i++) if (st.at[i] == k_walls[block]) { walls = st.v[i]; wf = 1; }
    if (have != 0x1FFu || !wf) return 0;
    memcpy(&g->cell, &v[0], 4);
    memcpy(&g->hscale, &v[1], 4);
    memcpy(&g->ref_y, &v[2], 4);
    memcpy(&g->min_x, &v[3], 4);
    memcpy(&g->min_z, &v[4], 4);
    memcpy(&g->max_x, &v[5], 4);
    memcpy(&g->max_z, &v[6], 4);
    g->count_x = v[7];
    g->count_z = v[8];
    g->walls = walls;
    return g->cell > 0.0f && g->min_x < g->max_x && g->min_z < g->max_z && g->count_x && g->count_x <= 4096 &&
           g->count_z && g->count_z <= 4096 && walls <= 4096;
}
const D2SGround *doa2u_stage_ground(int s)
{
    int a;
    if (s < 0 || s >= D2S_COUNT) return NULL;
    if (s_ground_ok[s]) return s_ground_ok[s] > 0 ? s_ground[s] : NULL;
    s_ground_ok[s] = -1;
    /* every ground the stage defines: Yozakura has one area but a second
     * ground (Ground::OtherData, its dat's last section) */
    for (a = 0; a < D2S_AREAS; a++)
        if (k_stage[s].area[a].va &&
            !replay_ground(k_stage[s].area[a].va, k_stage[s].area[a].len, k_stage[s].area[a].block, &s_ground[s][a])) {
            fprintf(stderr, "[%s] ground %d: DOA2.xbe's setup 0x%X could not be replayed\n", k_stage[s].info.tag, a, k_stage[s].area[a].va);
            fflush(stderr);
            return NULL;
        }
    s_ground_ok[s] = 1;
    return s_ground[s];
}

static void wr32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
/* ── growable output ────────────────────────────────────────────────────── */
typedef struct { uint8_t *p; size_t n, cap; int bad; } Out;
static void o_res(Out *o, size_t need)
{
    size_t cap;
    uint8_t *q;
    if (o->bad || need <= o->cap) return;
    cap = o->cap ? o->cap : 1u << 16;
    while (cap < need) cap *= 2;
    q = (uint8_t *)realloc(o->p, cap);
    if (!q) { o->bad = 1; return; }
    o->p = q; o->cap = cap;
}
static void o_put(Out *o, const void *d, size_t n) { o_res(o, o->n + n); if (o->bad) return; if (n) memcpy(o->p + o->n, d, n); o->n += n; }
static void o_u32(Out *o, uint32_t v) { uint8_t b[4]; wr32(b, v); o_put(o, b, 4); }
static void o_u16(Out *o, unsigned v) { uint8_t b[2] = { (uint8_t)v, (uint8_t)(v >> 8) }; o_put(o, b, 2); }
static void o_pad(Out *o, size_t a, int fill) { while (!o->bad && o->n % a) { uint8_t b = (uint8_t)fill; o_put(o, &b, 1); } }

#define FAIL(...) do { _snprintf_s(err, errlen, _TRUNCATE, __VA_ARGS__); goto fail; } while (0)
#define NEED(o, k) do { if ((size_t)(o) > n || (size_t)(k) > n - (size_t)(o)) FAIL("truncated at 0x%zX", (size_t)(o)); } while (0)

/* doa2u_convert.c's strips_for: DOA3 draws a strip record's range with a u16
 * byte count, so a long strip is cut where DOAU's own stitching restarts. */
static int strips_for(uint32_t start, uint32_t count, uint32_t stride, uint32_t out[][3], int max)
{
    uint32_t lim = 0xFFFF / stride - 2, s, rest;
    int k = 0;
    if (count <= lim) { out[0][0] = stride * (count + 2); out[0][1] = start; out[0][2] = count; return 1; }
    out[k][0] = stride * (lim + 2); out[k][1] = start; out[k][2] = lim; k++;
    rest = count - lim - 4; s = start + lim + 2;
    while (rest > lim) {
        if (k >= max - 1) return -1;
        out[k][0] = stride * (lim + 2); out[k][1] = s; out[k][2] = lim; k++;
        s += lim + 4; rest -= lim + 4;
    }
    if ((int32_t)rest <= 0) return -1;
    out[k][0] = stride * (rest + 2); out[k][1] = s; out[k][2] = rest; k++;
    return k;
}

/* ── stgNC.xpr ──────────────────────────────────────────────────────────────
 * DOAU object (DOA2.xbe XPRMaterial and the costume converter's reader):
 *   +0x10 sphere, +0x20 + 16k stream k {nv, vb (file offset), ni, ib},
 *   +0xA0 materials until a zero word: {id (bit 0 alpha), size in bytes,
 *   alpha, cull type, sphere, D3DMATERIAL8 (68 bytes), texture count,
 *   specularity (bit 0 lit, bit 1 specular), colour, textures (16 bytes
 *   each), ..., last 16 bytes: u16 stride, u16 stream, start, count, flags
 *   (0 = culled)}.
 * DOA3 object (FUN_00087100, FUN_0017DD20 and the stages on the disc):
 *   +0x10 + 16k stream k, +0x50 sphere, +0x60 materials {0x80000000 (bit
 *   0: fog off), size in dwords, alpha (high half 2: depth writes off),
 *   cull, sphere, mode, D3DMATERIAL8, texture count,
 *   textures, strip count, stream (FUN_0017DD20 puts it in the draw
 *   command: 2 for mode 2), strips {u16 bytes, u16 0, start, count,
 *   cull mode: 0, 0x900 CW, 0x901 CCW}}, then 0, 0x12345678 and the index buffers.
 * Vertex formats: DOAU stream 0 (stride 0x20, normals) is DOA3's stream 0;
 * DOAU stream 1 (stride 0x18, vertex colours) is DOA3's stream 2, which
 * DOA3 draws with mode 2. The mode is DOA3's lighting (0x17E8F0): 0 lit +
 * specular, 4 / 6 lit, 2 unlit; stream-0 materials take it from DOAU's
 * SpecularityType (rollback.494; before, 0 / 4 / 6 were read as unlit / lit
 * / lit + specular, which lit the unlit ones and dropped every highlight).
 *
 * 2026-12-24, skinned pieces (DOAU +0x04 = 1: Safari's and Suspension
 * Bridge's animals): a vertex has its weight after the position (0x24 bytes,
 * 0x1C with colours), the material's stride still says 0x20. DOA3's object
 * draw has no such format, and read at 0x20 they were shards: the vertices
 * are packed to 0x20 / 0x18 where they are and the weights (a float each)
 * put after them, with DOA2U_OBJ_WEIGHTS at +0x28 (stream 1, never used
 * here). d2s_fx_motion.c skins them; drawn as they are, they are rigid. */
static const int k_stream_map[4] = { 0, 2, -1, -1 };

int doa2u_stage_convert_xpr(const uint8_t *d, size_t n, uint8_t **out, size_t *out_n, char *err, size_t errlen)
{
    Out o = { 0 };
    uint32_t dbo, mdlsz, nobj, ntex, res, res_end, i, new_dbo, *obj_at = NULL;
    size_t q;
    if (n < 0x30 || memcmp(d, "XPR0", 4) || memcmp(d + 0x14, "MDL\0", 4)) FAIL("not a DOA2U stage xpr");
    dbo = rd32(d + 8); mdlsz = rd32(d + 0x10); nobj = rd32(d + 0x18); ntex = rd32(d + 0x1C);
    res = 0x14 + mdlsz;
    if (dbo > n || res > dbo || nobj == 0 || nobj > 640) FAIL("xpr header (dbo 0x%X, %u objects)", dbo, nobj);
    /* the resource table: vertex buffers (12 bytes) and textures (20), as they are */
    for (q = res;;) {
        uint32_t cid;
        NEED(q, 4);
        cid = rd32(d + q);
        if (cid == 0xFFFFFFFFu) { q += 4; break; }
        if (cid == 0x00800001u) q += 12;
        else if ((cid & 0x70000u) == 0x40000u) q += 20;
        else FAIL("resource %08X at 0x%zX", cid, q);
    }
    res_end = (uint32_t)q;
    obj_at = (uint32_t *)calloc(nobj, 4);
    if (!obj_at) FAIL("out of memory");
    o_res(&o, n + (1u << 20));
    o_put(&o, d, 0x28);   /* XPR0 header + MDL header, fixed up below */
    for (i = 0; i < nobj; i++) o_u32(&o, 0);
    o_u32(&o, 0);
    for (i = 0; i < nobj; i++) {
        uint32_t ob = rd32(d + 0x28 + 4 * i), m, k, hdr_at, mats_end;
        uint32_t ib_field[4] = { 0 };
        NEED(ob, 0xA0);
        if (memcmp(d + ob, "OBJ\0", 4)) FAIL("object %u is not OBJ", i);
        o_pad(&o, 4, 0);
        hdr_at = (uint32_t)o.n;
        obj_at[i] = hdr_at;
        {   uint8_t h[0x60];
            memset(h, 0, sizeof h);
            memcpy(h, "OBJ\0", 4);
            wr32(h + 4, 1);   /* stage object (DOA3's stages; rewritten when registered) */
            for (k = 0; k < 4; k++) {
                const uint8_t *s = d + ob + 0x20 + 16 * k;
                int t = k_stream_map[k];
                if (!rd32(s)) continue;
                if (t < 0) FAIL("object %u uses DOAU stream %u", i, k);
                wr32(h + 0x10 + 16 * t, rd32(s));                          /* vertices */
                wr32(h + 0x14 + 16 * t, rd32(s + 4) - dbo);                /* rebased below */
                wr32(h + 0x18 + 16 * t, rd32(s + 8));                      /* indices */
            }
            memcpy(h + 0x50, d + ob + 0x10, 16);
            o_put(&o, h, sizeof h);
        }
        for (m = ob + 0xA0;;) {
            uint32_t sz, tc, t, stride, slot, start, count, fl, alpha, cull, ct, cmode, mode, st[64][3], rec_at;
            int ns, s;
            NEED(m, 8);
            if (rd32(d + m) == 0) break;
            sz = rd32(d + m + 4);
            if (sz < 0x80) FAIL("object %u: material size 0x%X", i, sz);
            NEED(m, sz);
            tc = rd32(d + m + 0x64);
            if (tc > 4 || 0x70 + 16 * tc > sz - 0x10) FAIL("object %u: %u texture stages", i, tc);
            stride = rd32(d + m + sz - 0x10) & 0xFFFF; slot = rd32(d + m + sz - 0x10) >> 16;
            start = rd32(d + m + sz - 0x0C); count = rd32(d + m + sz - 0x08); fl = rd32(d + m + sz - 0x04);
            if (slot > 1 || !rd32(d + ob + 0x20 + 16 * slot)) FAIL("object %u: material on stream %u", i, slot);
            if (!stride) stride = slot ? 0x18 : 0x20;
            alpha = rd32(d + m) & 1;
            /* CullType (ApplyMaterialRenderStates 0x286C00): bits 0-1 the
             * cull mode (0x7B0278: none, D3DCULL_CW, D3DCULL_CCW), bit 2 fog
             * off, bit 3 depth writes off. DOA3's equivalents: the strips'
             * cull word, word 0 bit 0 (0x17E8F0: fog off) and word 2's high
             * half 2 (0x17DF00 / 0x180730: depth writes off). The strip flags
             * agree with bits 0-1 on all eleven stages (0 = culled). */
            ct = rd32(d + m + 0xC);
            cmode = (ct & 3) == 1 ? 0x900u : (ct & 3) == 2 ? 0x901u : 0u;
            if (!(ct & 3) && !fl) cmode = 0x900u;
            cull = cmode ? 1 : 0;
            if (slot == 1) mode = 2;
            else {
                /* rollback.494: DOAU SpecularityType (ApplyMaterialRenderStates
                 * 0x286C00: bit 0 LIGHTING, bit 1 SPECULARENABLE) to DOA3's mode
                 * (0x17E8F0, its only reader: 0 LIGHTING + SPECULARENABLE, 4 / 6
                 * LIGHTING alone, 2 neither) */
                uint32_t spec = rd32(d + m + 0x68);
                mode = !(spec & 1) ? 2u : (spec & 2) ? 0u : 4u;
            }
            ns = count ? strips_for(start, count, stride, st, 64) : 0;
            if (ns < 0) FAIL("object %u: strip split", i);
            rec_at = (uint32_t)o.n;
            o_u32(&o, 0x80000000u | ((ct >> 2) & 1)); o_u32(&o, 0);
            o_u32(&o, alpha | ((ct & 8) ? 0x20000u : 0)); o_u32(&o, cull);
            o_put(&o, d + m + 0x10, 16);
            o_u32(&o, mode);
            o_put(&o, d + m + 0x20, 68);
            o_u32(&o, tc);
            for (t = 0; t < tc; t++) {
                uint8_t r[16];
                memcpy(r, d + m + 0x70 + 16 * t, 16);
                /* DOA3 marks the texture stages of types 1, 3 and 4 with 1
                 * in their second word, and its combiner stages (0x888)
                 * carry 0x400 in the last, where DOAU has 0 */
                if (rd32(r + 4) == 0 && (rd32(r + 8) == 1 || rd32(r + 8) == 3 || rd32(r + 8) == 4)) wr32(r + 4, 1);
                if (rd32(r) == 0x888 && rd32(r + 12) == 0) wr32(r + 12, 0x400);
                o_put(&o, r, 16);
            }
            o_u32(&o, (uint32_t)ns); o_u32(&o, (uint32_t)k_stream_map[slot]);   /* the stream drawn */
            for (s = 0; s < ns; s++) {
                o_u16(&o, st[s][0]); o_u16(&o, 0);
                o_u32(&o, st[s][1]); o_u32(&o, st[s][2]); o_u32(&o, cmode);
            }
            if (o.bad) FAIL("out of memory");
            wr32(o.p + rec_at + 4, (uint32_t)(o.n - rec_at) / 4);
            m += sz;
        }
        mats_end = (uint32_t)o.n;
        (void)mats_end;
        o_u32(&o, 0); o_u32(&o, 0x12345678u);
        for (k = 0; k < 4; k++) {   /* index buffers, in DOA3 stream order */
            uint32_t src_k, ni, io;
            for (src_k = 0; src_k < 4 && k_stream_map[src_k] != (int)k; src_k++) {}
            if (src_k == 4 || !rd32(d + ob + 0x20 + 16 * src_k)) continue;
            ni = rd32(d + ob + 0x28 + 16 * src_k); io = rd32(d + ob + 0x2C + 16 * src_k);
            NEED(io, 2 * (size_t)ni);
            ib_field[k] = (uint32_t)o.n;
            o_put(&o, d + io, 2 * (size_t)ni);
            o_pad(&o, 4, 0);
        }
        if (o.bad) FAIL("out of memory");
        for (k = 0; k < 4; k++) if (ib_field[k]) wr32(o.p + hdr_at + 0x1C + 16 * k, ib_field[k]);
    }
    o_pad(&o, 4, 0);
    {   uint32_t res_at = (uint32_t)o.n;
        o_put(&o, d + res, res_end - res);
        o_pad(&o, 0x800, 0);
        new_dbo = (uint32_t)o.n;
        o_put(&o, d + dbo, n - dbo);
        if (o.bad) FAIL("out of memory");
        wr32(o.p + 4, (uint32_t)o.n);
        wr32(o.p + 8, new_dbo);
        wr32(o.p + 0x10, res_at - 0x14);
        wr32(o.p + 0x18, nobj);
        wr32(o.p + 0x1C, ntex);
        wr32(o.p + 0x20, 0);
        for (i = 0; i < nobj; i++) {
            uint32_t k;
            wr32(o.p + 0x28 + 4 * i, obj_at[i]);
            for (k = 0; k < 4; k++) {
                uint8_t *s = o.p + obj_at[i] + 0x10 + 16 * k;
                if (rd32(s)) wr32(s + 4, rd32(s + 4) + new_dbo);
            }
        }
        for (i = 0; i < nobj; i++) {   /* skinned pieces: the weights after the vertices */
            uint32_t ob = rd32(d + 0x28 + 4 * i), k, j, v;
            if (rd32(d + ob + 4) == 0) continue;
            if (rd32(d + ob + 4) != 1) FAIL("object %u has %u weights a vertex", i, rd32(d + ob + 4));
            for (k = 0; k < 2; k++) {
                uint32_t nv = rd32(d + ob + 0x20 + 16 * k), at = rd32(d + ob + 0x24 + 16 * k), to = k ? 0x18u : 0x20u;
                const uint8_t *src = d + at;
                uint8_t *dst;
                if (!nv) continue;
                if (at < dbo) FAIL("object %u: vertices at 0x%X", i, at);
                NEED(at, nv * (size_t)(to + 4));
                for (j = 0; j < i; j++) {
                    uint32_t oj = rd32(d + 0x28 + 4 * j);
                    if (rd32(d + oj + 0x20) && rd32(d + oj + 0x24) == at) break;
                }
                dst = o.p + new_dbo + (at - dbo);
                if (j == i)
                    for (v = 0; v < nv; v++) {
                        memcpy(dst + v * to, src + v * (to + 4), 12);
                        memcpy(dst + v * to + 12, src + v * (to + 4) + 16, to - 12);
                        memcpy(dst + nv * to + v * 4, src + v * (to + 4) + 12, 4);
                    }
                if (k == 0) wr32(o.p + obj_at[i] + 0x28, DOA2U_OBJ_WEIGHTS);
            }
        }
    }
    free(obj_at);
    *out = o.p; *out_n = o.n;
    return 1;
fail:
    free(obj_at);
    free(o.p);
    return 0;
}

/* â”€â”€ the dat â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
 * DOA3 (SetupFloorAndWalls 0xDBA40): a ground is 4 offsets {grid, wall
 * vertices (x, z), wall definitions (8 bytes, as DOAU's), end}; DOA3's newer
 * stages (CAV, BEA, WOD) keep the dat in an LNK container, its floor
 * setters (0xDAFF0 ...) taking section 0 from +0x10 when the count at +8 is
 * non-zero, stage code section k from +0x10 + 4k.
 *
 * Floor values (a cell's top 4 bits). DOAU (GetFloorTypeAtXZ 0x1448C0):
 * > 14 outside, 5 / 6 / 7 stage specials (5, 6 and 9 slippery: a hit
 * fighter slips, 0x104AE0; DOA3 slips on its material 6), the rest plain
 * ground; a stage's footstep function may tell its values apart
 * (Yozakura's 8, the paving; Koku An's lower area 5 / 6). DOA3 (GetFloorMaterialAt 0xDC6E0,
 * GetFloorMaterialOrBoundary 0xDC5E0): bit 3 outside the ring, bits 0-2 a
 * material (7 a damage floor), and every frame a fighter's bones over a
 * value >= 8 count as a wall hit (0x93210). Each stage's map (k_stage) takes
 * DOAU's values to DOA3's; DOAU's own are kept for the footsteps
 * (doa2u_stage_floor_type).
 *
 * Wall types. DOAU: splats on 0x12-0x15, 0x17, 0x18, 0x1A, 0x1B, 0x1F, 0x20,
 * 0x22, 0x26 (IsSplatWallType 0x102430); 0x14, 0x15, 0x17, 0x18, 0x1F, 0x20,
 * 0x26 are low walls where the wall is under 1.2 tall at the hit (its
 * vertices' y over the ground, 0x1473E0), 0x1A / 0x1B always, and a low
 * wall's splat is the bend over it (IsLowWallSplat 0x1062E0: splat row 7).
 * DOA3 has no wall heights: the type says it (IsFullWallSplatType 0xAB240:
 * 0x14 / 0x15 low, 0xA full; 8 no splat, ClassifyWallSplatOnWallHit
 * 0xA8EC0). A height-checked type maps to CUT: each wall is cut where its
 * height crosses 1.2 into low parts (0x14) and full ones (10), the new
 * vertices after DOAU's. */
#define LOW_WALL_TOP 1.2f
static uint8_t map_value(const Map *m, int n, uint8_t v)
{
    int i;
    for (i = 0; i < n && (m[i].from || m[i].to); i++) if (m[i].from == v) return m[i].to;
    return v;
}
/* DOAU's floor values per stage and area, kept for the footsteps */
static uint8_t *s_floor2u[D2S_COUNT][D2S_AREAS];
static int s_conv_floors_all;   /* rollback.487: doa2u_stage_convert_dat with a variant's floor map (Miyama's winter) */
static uint32_t s_floor2u_n[D2S_COUNT][D2S_AREAS];
int doa2u_stage_floor_type(int s, int area, float x, float z)
{
    const D2SGround *g = doa2u_stage_ground(s);
    uint32_t ix, iz;
    if (!g || area < 0 || area >= k_stage[s].info.areas || !s_floor2u[s][area]) return -1;
    g += area;
    if (!(x >= g->min_x && x <= g->max_x && z >= g->min_z && z <= g->max_z)) return 15;
    ix = (uint32_t)((x - g->min_x) / g->cell);
    iz = (uint32_t)((z - g->min_z) / g->cell);
    if (ix >= g->count_x || iz >= g->count_z || ix * g->count_z + iz >= s_floor2u_n[s][area]) return 15;
    return s_floor2u[s][area][ix * g->count_z + iz];
}
/* DOAU's SampleHeight (0x146E90): bilinear over the cell's corners */
static float ground_y(const D2SGround *g, const uint8_t *grid, float x, float z)
{
    float inv = 1.0f / g->cell, fx, fz;
    int ix = (int)((x - g->min_x) * inv), iz = (int)((z - g->min_z) * inv);
    uint32_t o;
    if (ix < 0) ix = 0;
    if (iz < 0) iz = 0;
    if ((uint32_t)ix + 1 >= g->count_x) ix = (int)g->count_x - 2;
    if ((uint32_t)iz + 1 >= g->count_z) iz = (int)g->count_z - 2;
    fx = (x - ((float)ix * g->cell + g->min_x)) * inv;
    fz = (z - ((float)iz * g->cell + g->min_z)) * inv;
    o = (uint32_t)ix * g->count_z + (uint32_t)iz;
#define H(k) (float)((grid[2 * (k)] | grid[2 * (k) + 1] << 8) & 0xFFF)
    return ((1.0f - fz) * (1.0f - fx) * H(o) + fz * (1.0f - fx) * H(o + 1) +
            (1.0f - fz) * fx * H(o + g->count_z) + fz * fx * H(o + g->count_z + 1)) *
           (g->hscale >= 1.0f ? 1.0f / g->hscale : g->hscale > 0.0f ? g->hscale : 1.0f / 1024.0f) + g->ref_y + 1.0f;   /* rollback.487: the area's HeightScaleFactor (DOA2U divides by it) */
#undef H
}
static void rdf(const uint8_t *p, float *f) { uint32_t v = rd32(p); memcpy(f, &v, 4); }
/* DOA2U's own walls per stage and area {ax, az, bx, bz, type}, kept for
 * the rules on DOA2U wall types (doa2u_stage_wall_type2u) */
typedef struct { float ax, az, bx, bz; uint8_t type; } Wall2u;
static Wall2u *s_wall2u[D2S_COUNT][D2S_AREAS];
static uint32_t s_wall2u_n[D2S_COUNT][D2S_AREAS];
int doa2u_danger_group(unsigned doa2u_id, int sub)
{
    switch (doa2u_id) {
    case 0x02: case 0x09: case 0x0D: case 0x14: case 0x18: case 0x1F: case 0x21:
    case 0x25: case 0x29: case 0x2A: case 0x31: case 0x33: case 0x38: return 1;
    case 0x05: return sub == 1;
    default: return 0;
    }
}
int doa2u_fallover_wall(int type) { return type == 0x14 || type == 0x15 || type == 0x26; }
int doa2u_stage_wall_type2u(int s, int area, float x, float z, float max_d, float *dist)
{
    uint32_t i;
    int best = -1;
    float bd = max_d * max_d;
    if (s < 0 || s >= D2S_COUNT || area < 0 || area >= D2S_AREAS || !s_wall2u[s][area]) return -1;
    for (i = 0; i < s_wall2u_n[s][area]; i++) {
        const Wall2u *w = &s_wall2u[s][area][i];
        float dx = w->bx - w->ax, dz = w->bz - w->az, l2 = dx * dx + dz * dz, t = 0.0f, px, pz, d2;
        if (l2 > 1e-12f) { t = ((x - w->ax) * dx + (z - w->az) * dz) / l2; t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t; }
        px = w->ax + dx * t - x; pz = w->az + dz * t - z;
        d2 = px * px + pz * pz;
        if (d2 <= bd) { bd = d2; best = w->type; }
    }
    if (dist && best >= 0) *dist = sqrtf(bd);
    return best;
}
/* DOA2U's QueryNearestWall 0x145750 with query type 3 (FindNearestWallForFighter
 * 0x146230 for fighter 0's ground, which IsNearestWallFallOver 0x105030 asks):
 * only walls of a type over 0xE that are not 0xFE count, at any distance; the
 * key is GetSignedDistanceToWall 0x144940 (squared distance to the segment,
 * past an end biased by 1e-4 of the projection), a tie going to the higher
 * type. QueryWall 0x144A90 then returns the picked wall's type. */
int doa2u_stage_wall_nearest2u(int s, int area, float x, float z)
{
    uint32_t i;
    int best = -1;
    float bd = 0.0f;
    if (s < 0 || s >= D2S_COUNT || area < 0 || area >= D2S_AREAS || !s_wall2u[s][area]) return -1;
    for (i = 0; i < s_wall2u_n[s][area]; i++) {
        const Wall2u *w = &s_wall2u[s][area][i];
        float wx = w->bx - w->ax, wz = w->bz - w->az, dx = x - w->ax, dz = z - w->az, dot = wz * dz + wx * dx, d;
        if (w->type <= 0x0E || w->type == 0xFE) continue;
        if (dot <= 0.0f) d = dx * dx + dz * dz - dot * 0.0001f;
        else {
            float ex = x - w->bx, ez = z - w->bz, edot = wz * ez + wx * ex;
            if (edot >= 0.0f) d = edot * 0.0001f + ex * ex + ez * ez;
            else {
                float l = sqrtf(wx * wx + wz * wz), c = l > 1e-12f ? (wz * dx - wx * dz) / l : 0.0f;
                d = c * c;
            }
        }
        if (best < 0 || d < bd || (d == bd && w->type > best)) { bd = d; best = w->type; }
    }
    return best;
}
/* area `a` of stage `s`: its ground table at `base` (sub[0..2] = grid, wall
 * vertices, wall definitions) in DOA3's form */
static int ground_out(int s, int a, Out *o, const uint8_t *d, size_t n, uint32_t base, const uint32_t sub[3], const D2SGround *g,
                      char *err, size_t errlen)
{
    const AreaDef *ad = &k_stage[s].area[a];
    size_t at = o->n;
    uint32_t i, k, cells = g->count_x * g->count_z, walls = g->walls, nv, extra = 0, ncut = 0;
    const uint8_t *grid = d + base + sub[0];
    float (*xv)[2] = NULL;
    uint8_t *wd = NULL;
    size_t wn = 0;
    /* 2026-12-20: on a stage of DOA2U's danger-wall group (doa2u_danger_group)
     * a full fall-over wall (0x14 / 0x15 / 0x26) that would come out as DOA3's
     * plain wall 10 is DOA3's danger wall 0xC instead (as Cyclotron's and
     * Danger Zone's rows map it). DOA3's 0xA8EC0 then gives WallSplatState 4
     * for a triggered splat on it (0xABAE0 approves the danger group,
     * rollback.492), 0xA7990 adds the danger damage (0x2D3B60, DOA2U's
     * 0x6A8020 values) and 0xA8B10 keeps a slam into it (0xAA440): DOA2U's
     * 0x103E30 / 0x107550 / 0x105030 on these walls. Before, Ray House, Biolab
     * and Crimson's lower stage had them as 10: no state 4, and the stage
     * code guessed the wall from the nearest DOA2U wall within 1.5 of a
     * plain splat (Ray House's breaks missed hits and took others). Low cut
     * pieces stay DOA3's low wall 0x14. */
    int danger = doa2u_danger_group(k_stage[s].info.doa2u_id, a);
    uint32_t ndanger = 0, nrail = 0;
    NEED(base + sub[0], 2 * (size_t)cells);
    if (sub[2] < sub[1]) FAIL("dat: wall vertices");
    NEED(base + sub[1], sub[2] - sub[1]);
    NEED(base + sub[2], 8 * (size_t)walls);
    nv = (sub[2] - sub[1]) / 12;
    free(s_wall2u[s][a]);
    s_wall2u[s][a] = (Wall2u *)calloc(walls ? walls : 1, sizeof(Wall2u));
    s_wall2u_n[s][a] = 0;
    for (i = 0; s_wall2u[s][a] && i < walls; i++) {
        const uint8_t *w = d + base + sub[2] + 8 * (size_t)i;
        uint32_t va_ = (uint32_t)w[0] | (uint32_t)w[1] << 8, vb = (uint32_t)w[2] | (uint32_t)w[3] << 8;
        Wall2u *o2 = &s_wall2u[s][a][s_wall2u_n[s][a]];
        if (va_ >= nv || vb >= nv) continue;
        rdf(d + base + sub[1] + 12 * (size_t)va_, &o2->ax); rdf(d + base + sub[1] + 12 * (size_t)va_ + 8, &o2->az);
        rdf(d + base + sub[1] + 12 * (size_t)vb, &o2->bx); rdf(d + base + sub[1] + 12 * (size_t)vb + 8, &o2->bz);
        o2->type = w[6];
        s_wall2u_n[s][a]++;
    }
    {   /* testing (rollback.495): DOA3_D2S_WALLDUMP=1 lists DOA2U's walls by area */
        static int s_dump = -1;
        if (s_dump < 0) { const char *v = getenv("DOA3_D2S_WALLDUMP"); s_dump = v && *v == '1'; }
        if (s_dump)
            for (i = 0; i < s_wall2u_n[s][a]; i++) {
                const Wall2u *q = &s_wall2u[s][a][i];
                fprintf(stderr, "[%s] wall a%d #%u type %02X (%.2f %.2f) - (%.2f %.2f)\n", k_stage[s].info.tag, a, i, q->type, q->ax, q->az, q->bx, q->bz);
            }
    }
    o_u32(o, 0x10); o_u32(o, 0); o_u32(o, 0); o_u32(o, 0);
    o_put(o, grid, 2 * (size_t)cells);
    if (o->bad) FAIL("out of memory");
    {   uint8_t *c = o->p + o->n - 2 * (size_t)cells;
        free(s_floor2u[s][a]);
        s_floor2u[s][a] = (uint8_t *)malloc(cells);
        s_floor2u_n[s][a] = s_floor2u[s][a] ? cells : 0;
        for (i = 0; i < cells; i++) {
            uint8_t v = (uint8_t)(c[2 * i + 1] >> 4);
            if (s_floor2u[s][a]) s_floor2u[s][a][i] = v;
            c[2 * i + 1] = (uint8_t)((c[2 * i + 1] & 0x0F) |
                                     ((s_conv_floors_all ? (v == 15 ? 8 : 6) : map_value(ad->floors, 6, v)) & 15) << 4);   /* rollback.487: winter's map */
        }
    }
    o_pad(o, 4, 0);
    if (o->bad) FAIL("out of memory");
    wr32(o->p + at + 4, (uint32_t)(o->n - at));
    /* the wall definitions: CUT types cut at LOW_WALL_TOP (new vertices
     * after DOAU's); 64 pieces a wall at most */
    wd = (uint8_t *)malloc(8 * (size_t)(walls ? walls : 1) * 64);   /* rollback.489: White Storm's ledge has none */
    xv = (float (*)[2])malloc(sizeof *xv * ((size_t)walls * 64 + 1));
    if (!wd || !xv) FAIL("out of memory");
    for (i = 0; i < walls; i++) {
        uint8_t w[8], to_type, full, lowt = 20;
        uint32_t va_, vb;
        float pa[3], pb[3];
        memcpy(w, d + base + sub[2] + 8 * (size_t)i, 8);
        /* 2026-12-12: DOA2U's type kept in +7 (its type is a u16 at +6, so
         * +7 is 0; DOA3 reads only the byte at +6). The camera's wall
         * query (type 2, 0xDC7D0's override in recomp_manual.c) judges each
         * wall by DOA2U's rule on it (IsWallSkippedByQuery2 0x33BC0), since
         * the DOA3 type chosen for the fighters can see or hide it otherwise
         * (Koku An's walkway panels, 0x14 -> 0x18). Cut pieces copy w. */
        w[7] = w[6];
        va_ = (uint32_t)w[0] | (uint32_t)w[1] << 8;
        vb = (uint32_t)w[2] | (uint32_t)w[3] << 8;
        to_type = map_value(ad->walls, 8, w[6]);
        /* rollback.487: DOA2U's cliff / ledge edge 0x21 (pass-through, as 0x16:
         * ClassifyWallSplatOnWallHit 0x103E30) is DOA3's pass-through 0xE
         * unless the stage maps it: DOA3's own stage-fall throws (0xA96A0
         * kind 0) take a fighter over a 0xE wall within reach, on any stage
         * (guide 0.1: DOA3's throws, not DOA2U's HandleStageFallThrowMoves).
         * PAUSED with the multi-tier work (the user, 2026-12-08): a stage maps
         * 0x21 -> 0x0E in its AreaDef when it has a tier to fall to; no default */
        if (0 && to_type == 0x21 && w[6] == 0x21) to_type = 0x0E;
        full = danger && doa2u_fallover_wall(w[6]) ? 0x0C : 10;
        if (to_type == 10 && full == 0x0C) to_type = 0x0C;
        if (to_type == 0x0C && full == 0x0C) ndanger++;
        /* 2026-12-24: DOA2U tests a fall-over wall's height as well (IsLowWallSplat
         * 0x1062E0, IsWallTallEnough 0x106360): Aerial Gardens' railings are
         * 0.5-1.0 tall. As 0x18 throughout, DOA3 took them for full walls and
         * gave every wall throw. A low piece is 0xD: still a fall-over wall
         * (state 4), and low for the splat and the wall throws (d2s_low_rail) */
        if (to_type == RAIL) { full = 0x18; lowt = 0x0D; }
        if ((to_type == CUT || to_type == RAIL) && va_ < nv && vb < nv) {
            /* the height over the ground along the wall, 32 steps */
            enum { STEPS = 32 };
            float h[STEPS + 1], t0 = 0.0f;
            uint32_t from = va_, j;
            int low;
            ncut++;
            rdf(d + base + sub[1] + 12 * (size_t)va_, &pa[0]); rdf(d + base + sub[1] + 12 * (size_t)va_ + 4, &pa[1]); rdf(d + base + sub[1] + 12 * (size_t)va_ + 8, &pa[2]);
            rdf(d + base + sub[1] + 12 * (size_t)vb, &pb[0]); rdf(d + base + sub[1] + 12 * (size_t)vb + 4, &pb[1]); rdf(d + base + sub[1] + 12 * (size_t)vb + 8, &pb[2]);
            for (j = 0; j <= STEPS; j++) {
                float t = (float)j / STEPS;
                h[j] = pa[1] + (pb[1] - pa[1]) * t - ground_y(g, grid, pa[0] + (pb[0] - pa[0]) * t, pa[2] + (pb[2] - pa[2]) * t);
            }
            low = h[0] < LOW_WALL_TOP;
            for (j = 1; j <= STEPS; j++) {
                int lj = h[j] < LOW_WALL_TOP;
                float t;
                uint32_t to;
                if (lj == low) continue;
                /* the crossing, between steps j - 1 and j: a piece up to it
                 * (none when it is too short: the type changes there) */
                t = ((float)(j - 1) + (LOW_WALL_TOP - h[j - 1]) / (h[j] - h[j - 1])) / STEPS;
                if (t - t0 >= 1e-3f && t <= 1.0f - 1e-3f) {
                    xv[extra][0] = pa[0] + (pb[0] - pa[0]) * t;
                    xv[extra][1] = pa[2] + (pb[2] - pa[2]) * t;
                    to = nv + extra++;
                    memcpy(wd + wn, w, 8);
                    wd[wn] = (uint8_t)from; wd[wn + 1] = (uint8_t)(from >> 8);
                    wd[wn + 2] = (uint8_t)to; wd[wn + 3] = (uint8_t)(to >> 8);
                    wd[wn + 6] = low ? lowt : full;
                    if (!low && full == 0x0C) ndanger++;
                    if (low && lowt == 0x0D) nrail++;
                    wn += 8;
                    from = to; t0 = t;
                }
                low = lj;
            }
            /* the last piece, up to b */
            memcpy(wd + wn, w, 8);
            wd[wn] = (uint8_t)from; wd[wn + 1] = (uint8_t)(from >> 8);
            wd[wn + 6] = low ? lowt : full;
            if (!low && full == 0x0C) ndanger++;
            if (low && lowt == 0x0D) nrail++;
            wn += 8;
            continue;
        }
        w[6] = to_type == CUT || to_type == RAIL ? full : to_type;
        memcpy(wd + wn, w, 8);
        wn += 8;
    }
    if (nv + extra > 0xFFFF) FAIL("dat: too many wall vertices");
    /* the wall vertices run up to the definitions (definitions index them
     * with their first two u16s); DOAU keeps (x, y, z), DOA3 (x, z) */
    for (i = 0; i < nv; i++) {
        size_t v = base + sub[1] + 12 * (size_t)i;
        o_put(o, d + v, 4);       /* x */
        o_put(o, d + v + 8, 4);   /* z */
    }
    for (k = 0; k < extra; k++) o_put(o, xv[k], 8);
    if (o->bad) FAIL("out of memory");
    wr32(o->p + at + 8, (uint32_t)(o->n - at));
    o_put(o, wd, wn);
    if (o->bad) FAIL("out of memory");
    wr32(o->p + at + 12, (uint32_t)(o->n - at));
    fprintf(stderr, "[%s] area %d: %u x %u cells, walls: %u of DOA2U's (%u cut at %.1f), %u after cutting, height scale %g%s\n",
            k_stage[s].info.tag, a, g->count_x, g->count_z, walls, ncut, LOW_WALL_TOP, (unsigned)(wn / 8), g->hscale,
            g->hscale != 0.0f && g->hscale != 1024.0f && g->hscale != 1.0f / 1024.0f ? " (not DOA3's 1024: the area's own step, g_d2s_hscale)" : "");
    if (nrail) fprintf(stderr, "[%s] area %d: %u low fall-over wall piece(s) -> DOA3 0xD (a half wall)\n", k_stage[s].info.tag, a, nrail);
    if (ndanger) fprintf(stderr, "[%s] area %d: %u wall piece(s) DOA2U fall-over -> DOA3 danger wall 0xC (DOA2U's danger group)\n",
                         k_stage[s].info.tag, a, ndanger);
    fflush(stderr);
    free(wd); free(xv);
    return 1;
fail:
    free(wd); free(xv);
    return 0;
}
int doa2u_stage_convert_dat(int s, const uint8_t *d, size_t n, uint8_t **out, size_t *out_n, char *err, size_t errlen)
{
    Out o = { 0 };
    uint32_t top[65], nsec = 0, i, at[D2S_SECTIONS];
    const StageDef *sd;
    const D2SGround *gr;
    if (s < 0 || s >= D2S_COUNT) FAIL("no such stage");
    sd = &k_stage[s];
    if (!(gr = doa2u_stage_ground(s))) FAIL("the grounds could not be read from %s", DOA2U_XBE_NAME);
    if (n < 0x30) FAIL("not a DOAU stage dat");
    /* the section offsets: the first gives the table's size, a 0 ends it */
    if (rd32(d) < 4 || rd32(d) > 256 || rd32(d) % 4) FAIL("dat: section table 0x%X", rd32(d));
    for (i = 0; i < rd32(d) / 4u && rd32(d + 4 * i); i++) top[nsec++] = rd32(d + 4 * i);
    top[nsec] = (uint32_t)n;
    for (i = 0; i < nsec; i++) if (top[i] > top[i + 1] || top[i + 1] > n) FAIL("dat: section %u", i);
    for (i = 0; i < sd->out_n; i++)
        if (sd->out_src[i] >= 0 && (uint32_t)sd->out_src[i] >= nsec) FAIL("dat: %u sections, section %d wanted", nsec, sd->out_src[i]);
    o_put(&o, "LNK\0" "0100", 8); o_u32(&o, sd->out_n); o_u32(&o, 0x10);
    for (i = 0; i < sd->out_n; i++) o_u32(&o, 0);
    for (i = 0; i < sd->out_n; i++) {
        int src = sd->out_src[i];
        o_pad(&o, 16, 0);
        at[i] = (uint32_t)o.n;
        if (src >= 0) o_put(&o, d + top[src], top[src + 1] - top[src]);
        else {
            int a = -1 - src;
            const AreaDef *ad = &sd->area[a];
            uint32_t base = top[ad->in_sec], sub[3];
            NEED(base, 4u * (ad->in_sub + 3u));
            sub[0] = rd32(d + base + 4u * ad->in_sub);
            sub[1] = rd32(d + base + 4u * ad->in_sub + 4u);
            sub[2] = rd32(d + base + 4u * ad->in_sub + 8u);
            /* the grid's size follows from DOA2.xbe's counts; check it against the file */
            if (sub[1] < sub[0] || sub[1] - sub[0] < 2u * gr[a].count_x * gr[a].count_z) FAIL("dat: area %d's grid size", a);
            if (!ground_out(s, a, &o, d, n, base, sub, &gr[a], err, errlen)) goto fail;
        }
    }
    if (o.bad) FAIL("out of memory");
    /* DOA3's stage slot holds 0x100000 of dat (rollback.485's 0x140000 slot) */
    if (o.n > 0x100000u) FAIL("dat: %zu bytes, over the slot's 0x100000", o.n);
    for (i = 0; i < sd->out_n; i++) wr32(o.p + 0x10 + 4 * i, at[i]);
    *out = o.p; *out_n = o.n;
    return 1;
fail:
    free(o.p);
    return 0;
}

/* ── datahdd.afs and the provider ─────────────────────────────────────── */
static int hdd_path(wchar_t *p, size_t cap)
{
    const wchar_t *dir = xbox_path_doa2u_dir();
    if (!dir || !dir[0]) return 0;
    return swprintf_s(p, cap, L"%s\\%S", dir, DOA2U_HDD_NAME) > 0;
}
int doa2u_stage_archive_imported(void)
{
    wchar_t p[MAX_PATH];
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!hdd_path(p, MAX_PATH) || !GetFileAttributesExW(p, GetFileExInfoStandard, &fa)) return 0;
    return !(fa.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fa.nFileSizeHigh == 0 && fa.nFileSizeLow == DOA2U_HDD_SIZE;
}
int doa2u_stage_imported(void) { return doa2u_stage_archive_imported() && doa2u_xbe_imported(); }
/* 2026-12-20: DOA2U's music and voices (recomp/d2s_audio.c) */
static int d2u_file(const char *name, wchar_t *p, size_t cap)
{
    const wchar_t *dir = xbox_path_doa2u_dir();
    return dir && dir[0] && swprintf_s(p, cap, L"%s\\%S", dir, name) > 0;
}
static int d2u_file_is(const char *name, uint32_t size)
{
    wchar_t p[MAX_PATH];
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!d2u_file(name, p, MAX_PATH) || !GetFileAttributesExW(p, GetFileExInfoStandard, &fa)) return 0;
    return !(fa.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fa.nFileSizeHigh == 0 && fa.nFileSizeLow == size;
}
int doa2u_audio_imported(void) { return d2u_file_is(DOA2U_BGM_NAME, DOA2U_BGM_SIZE) && d2u_file_is(DOA2U_VOICE_NAME, DOA2U_VOICE_SIZE); }
int doa2u_stage_remove(char *err, size_t errlen)
{
    wchar_t p[MAX_PATH];
    DWORD le;
    static const char *const audio[2] = { DOA2U_BGM_NAME, DOA2U_VOICE_NAME };
    int i;
    for (i = 0; i < 2; i++)   /* 2026-12-20: the music and voices go with the stages */
        if (d2u_file(audio[i], p, MAX_PATH) && !DeleteFileW(p) && (le = GetLastError()) != ERROR_FILE_NOT_FOUND && le != ERROR_PATH_NOT_FOUND) {
            _snprintf_s(err, errlen, _TRUNCATE, "The stage could not be removed (%s, error %lu).", audio[i], le);
            return 0;
        }
    if (!hdd_path(p, MAX_PATH)) { _snprintf_s(err, errlen, _TRUNCATE, "The game's D_2U folder could not be found."); return 0; }
    if (!DeleteFileW(p)) {
        le = GetLastError();
        if (le != ERROR_FILE_NOT_FOUND && le != ERROR_PATH_NOT_FOUND) {
            _snprintf_s(err, errlen, _TRUNCATE, "The stage could not be removed (%s, error %lu).", DOA2U_HDD_NAME, le);
            return 0;
        }
    }
    return doa2u_xbe_remove(err, errlen);
}

/* The files: per stage its xpr, dat and env bank (served, converted on
 * first open), then the shared ones (not served): DOA2U's Stage Select
 * sprites and game_se.wva (the footstep waves). */
#define F_XPR 0
#define F_DAT 1
#define F_ENV 2
#define F_PER 3
#define F_SEL (D2S_COUNT * F_PER)
#define F_SE  (F_SEL + 1)
#define F_EFC (F_SEL + 2)   /* 2026-12-20: efc0.xpr, DOA2U's effect objects (the slot before F_VAR, padding until then) */
/* rollback.487: the variants (Miyama's seasons, MIYAMA_PORT.md "Core
 * changes"), each its own xpr, dat and env slots after the shared ones; the
 * stage's T: names serve the current variant's. The dats are DOA2U's same
 * file: a variant with no floor map of its own serves the stage's. Env
 * banks by DOA2.xbe's g_awStageEnvBankFileIds (0x3F -> env_MISM). */
typedef struct { int8_t stage; uint8_t v, doa2u_id; const char *afs_xpr, *afs_env; uint8_t floors_all; } VariantDef;
static const VariantDef k_var[] = {
    { D2S_MIYAMA, 1, 0x3F, "stage_MISM.xpr", "env_MISM.wva", 0 },   /* spring / summer (UP from Autumn) */
    { D2S_MIYAMA, 2, 0x40, "stage_MIAU.xpr", "env_MIAU.wva", 0 },   /* fall (default, UP + DOWN) */
    { D2S_MIYAMA, 3, 0x41, "stage_MIWI.xpr", "env_MIWI.wva", 1 },   /* winter (DOWN from Autumn): floors 0..14 -> 6 (slippery), 15 -> 8 */
};
#define N_VAR ((int)(sizeof k_var / sizeof k_var[0]))
#define F_VAR ((F_SE + F_PER) / F_PER * F_PER)   /* a multiple of F_PER: a slot's kind is k % F_PER */
#define F_LOGO (F_VAR + N_VAR * F_PER)   /* 2026-12-23: spLogo.xpr, DOA2U's logo (Stage Select, not served) */
#define F_COUNT (F_LOGO + 1)
static int8_t s_variant[D2S_COUNT];
static int var_index(int s, int v)
{
    int i;
    for (i = 0; i < N_VAR; i++) if (k_var[i].stage == s && k_var[i].v == v) return i;
    return -1;
}
static struct { const char *afs_name, *name; int stage; uint32_t off, size; uint8_t *data; uint32_t n; int failed; uint8_t arch; } s_file[F_COUNT];
/* rollback.487: the second source, DOA2U's datadvd.afs (the costume import's
 * archive, in the same D_2U folder, checked by its size): the lower tiers'
 * and Opera 0x0B's files are there. A file not in datahdd.afs is looked up
 * in it by name (s_file[k].arch 1). */
#define DOA2U_DVD_AFS_NAME "datadvd.afs"
#define DOA2U_DVD_AFS_SIZE 381280256u   /* doa2u_costumes.h DOA2U_DVD_SIZE (FNV checked at its import) */
static int arch_path(int arch, wchar_t *p, size_t cap)
{
    const wchar_t *dir = xbox_path_doa2u_dir();
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!arch) return hdd_path(p, cap);
    if (!dir || !dir[0] || swprintf_s(p, cap, L"%s\\%S", dir, DOA2U_DVD_AFS_NAME) <= 0) return 0;
    return GetFileAttributesExW(p, GetFileExInfoStandard, &fa) && fa.nFileSizeHigh == 0 && fa.nFileSizeLow == DOA2U_DVD_AFS_SIZE;
}
static CRITICAL_SECTION s_cs;
static int s_ok = -1;
static int s_stage_ok[D2S_COUNT];

static void files_setup(void)
{
    int s;
    for (s = 0; s < F_COUNT; s++) { s_file[s].afs_name = s_file[s].name = ""; s_file[s].stage = -1; }   /* rollback.487: the padding slot before F_VAR too */
    for (s = 0; s < D2S_COUNT; s++) {
        s_file[s * F_PER + F_XPR].afs_name = k_stage[s].afs_xpr; s_file[s * F_PER + F_XPR].name = k_stage[s].info.t_xpr;
        s_file[s * F_PER + F_DAT].afs_name = k_stage[s].afs_dat; s_file[s * F_PER + F_DAT].name = k_stage[s].info.t_dat;
        s_file[s * F_PER + F_ENV].afs_name = k_stage[s].afs_env; s_file[s * F_PER + F_ENV].name = k_stage[s].info.t_env;
        s_file[s * F_PER + F_XPR].stage = s_file[s * F_PER + F_DAT].stage = s_file[s * F_PER + F_ENV].stage = s;
    }
    s_file[F_SEL].afs_name = "spStgsel.xpr"; s_file[F_SEL].name = ""; s_file[F_SEL].stage = -1;
    s_file[F_SE].afs_name = "game_se.wva"; s_file[F_SE].name = ""; s_file[F_SE].stage = -1;
    s_file[F_EFC].afs_name = "efc0.xpr"; s_file[F_EFC].name = ""; s_file[F_EFC].stage = -1;
    s_file[F_LOGO].afs_name = "spLogo.xpr"; s_file[F_LOGO].name = ""; s_file[F_LOGO].stage = -1;
    for (s = 0; s < N_VAR; s++) {   /* rollback.487: no T: name of their own */
        int b = F_VAR + s * F_PER, st = k_var[s].stage;
        s_file[b + F_XPR].afs_name = k_var[s].afs_xpr;
        s_file[b + F_DAT].afs_name = k_stage[st].afs_dat;
        s_file[b + F_ENV].afs_name = k_var[s].afs_env;
        s_file[b + F_XPR].name = s_file[b + F_DAT].name = s_file[b + F_ENV].name = "";
        s_file[b + F_XPR].stage = s_file[b + F_DAT].stage = s_file[b + F_ENV].stage = st;
    }
}

#define X_ENV_FILE_IDS   0x693D90u   /* g_awStageEnvBankFileIds */
#define X_HDD_FIRST_FILE 974u        /* DOA2U's file id of datahdd.afs entry 0 */
static int find_entries_in(int arch)   /* rollback.487: 0 datahdd.afs, 1 datadvd.afs (files not found in the first) */
{
    wchar_t p[MAX_PATH];
    FILE *f;
    uint32_t hdr[2], *tab = NULL, nt[2], i, k;
    char *names = NULL;
    int found = 0;
    if (!arch_path(arch, p, MAX_PATH) || _wfopen_s(&f, p, L"rb") || !f) return 0;
    if (fread(hdr, 1, 8, f) != 8 || hdr[0] != 0x00534641u || !hdr[1] || hdr[1] > 100000) goto out;
    tab = (uint32_t *)malloc((size_t)hdr[1] * 8 + 8);
    if (!tab || fread(tab, 1, (size_t)hdr[1] * 8 + 8, f) != (size_t)hdr[1] * 8 + 8) goto out;
    nt[0] = tab[hdr[1] * 2]; nt[1] = tab[hdr[1] * 2 + 1];
    if (!nt[0] && tab[0] >= 8) { _fseeki64(f, tab[0] - 8, SEEK_SET); if (fread(nt, 1, 8, f) != 8) goto out; }
    if (!nt[0] || nt[1] < hdr[1] * 0x30u || nt[1] >= 0x1000000u) goto out;
    names = (char *)malloc(nt[1]);
    if (!names || _fseeki64(f, nt[0], SEEK_SET) || fread(names, 1, nt[1], f) != nt[1]) goto out;
    for (k = 0; k < F_COUNT; k++) if (s_file[k].afs_name[0] && (!arch || !s_file[k].size))
        for (i = 0; i < hdr[1]; i++)
            if (!_strnicmp(names + 0x30 * i, s_file[k].afs_name, 32)) {
                s_file[k].off = tab[2 * i]; s_file[k].size = tab[2 * i + 1];
                s_file[k].arch = (uint8_t)arch;
                found++;
                break;
            }
    if (arch) goto out;   /* DOA2.xbe's env file ids are datahdd.afs's */
    /* a stage's env bank is the one DOA2U loads for it:
     * g_awStageEnvBankFileIds 0x693D90 (u16 file id by stage id, -1 none),
     * datahdd.afs entry = file id - X_HDD_FIRST_FILE (Yozakura 1383: entry
     * 409, env_NC.wva); the name stays the check */
    for (k = 0; k < D2S_COUNT; k++) {
        const uint8_t *e = (const uint8_t *)doa2u_xbe_at(X_ENV_FILE_IDS + 2u * k_stage[k].info.doa2u_id, 2);
        uint32_t id = e ? (uint32_t)e[0] | (uint32_t)e[1] << 8 : 0xFFFFu, x = k * F_PER + F_ENV;
        if (id == 0xFFFFu || id < X_HDD_FIRST_FILE || id - X_HDD_FIRST_FILE >= hdr[1]) continue;
        i = id - X_HDD_FIRST_FILE;
        if (_strnicmp(names + 0x30 * i, s_file[x].afs_name, 32))
            fprintf(stderr, "[%s] DOA2.xbe's env bank is %.32s, not %s: taking DOA2.xbe's\n", k_stage[k].info.tag, names + 0x30 * i, s_file[x].afs_name);
        if (!s_file[x].size) found++;
        s_file[x].off = tab[2 * i]; s_file[x].size = tab[2 * i + 1];
    }
    for (k = 0; k < (uint32_t)N_VAR; k++) {   /* rollback.487: the variants' env banks, the same way */
        const uint8_t *e = (const uint8_t *)doa2u_xbe_at(X_ENV_FILE_IDS + 2u * k_var[k].doa2u_id, 2);
        uint32_t id = e ? (uint32_t)e[0] | (uint32_t)e[1] << 8 : 0xFFFFu, x = F_VAR + k * F_PER + F_ENV;
        if (id == 0xFFFFu || id < X_HDD_FIRST_FILE || id - X_HDD_FIRST_FILE >= hdr[1]) continue;
        i = id - X_HDD_FIRST_FILE;
        if (_strnicmp(names + 0x30 * i, s_file[x].afs_name, 32))
            fprintf(stderr, "[%s] variant %u: DOA2.xbe's env bank is %.32s, not %s: taking DOA2.xbe's\n", k_stage[k_var[k].stage].info.tag,
                    k_var[k].v, names + 0x30 * i, s_file[x].afs_name);
        s_file[x].off = tab[2 * i]; s_file[x].size = tab[2 * i + 1];
    }
out:
    free(names); free(tab);
    fclose(f);
    return found;
}
static int find_entries(void)
{
    int n = find_entries_in(0), d = find_entries_in(1);
    if (d) fprintf(stderr, "[DOA2U STAGES] %d stage files from %s\n", d, DOA2U_DVD_AFS_NAME);
    return n + d;
}
static uint8_t *read_entry(int k)
{
    wchar_t p[MAX_PATH];
    FILE *f;
    uint8_t *b;
    if (!s_file[k].size || s_file[k].size > (64u << 20) || !arch_path(s_file[k].arch, p, MAX_PATH) || _wfopen_s(&f, p, L"rb") || !f) return NULL;
    b = (uint8_t *)malloc(s_file[k].size);
    if (b && (_fseeki64(f, s_file[k].off, SEEK_SET) || fread(b, 1, s_file[k].size, f) != s_file[k].size)) { free(b); b = NULL; }
    fclose(f);
    return b;
}
/* 2026-12-20: a datahdd.afs entry by name (DOA2U's common animation files,
 * anime_cm.bin and comon.mot, for d2s_vault.c), read whole; malloc'd, NULL
 * when the archive is not imported or the entry is missing. Needs no stage
 * setup (read at boot). */
uint8_t *doa2u_hdd_file(const char *name, uint32_t *n)
{
    wchar_t p[MAX_PATH];
    FILE *f;
    uint32_t hdr[2], *tab = NULL, nt[2], i;
    char *names = NULL;
    uint8_t *b = NULL;
    *n = 0;
    if (!doa2u_stage_archive_imported() || !hdd_path(p, MAX_PATH) || _wfopen_s(&f, p, L"rb") || !f) return NULL;
    if (fread(hdr, 1, 8, f) != 8 || hdr[0] != 0x00534641u || !hdr[1] || hdr[1] > 100000) goto out;
    tab = (uint32_t *)malloc((size_t)hdr[1] * 8 + 8);
    if (!tab || fread(tab, 1, (size_t)hdr[1] * 8 + 8, f) != (size_t)hdr[1] * 8 + 8) goto out;
    nt[0] = tab[hdr[1] * 2]; nt[1] = tab[hdr[1] * 2 + 1];
    if (!nt[0] && tab[0] >= 8) { _fseeki64(f, tab[0] - 8, SEEK_SET); if (fread(nt, 1, 8, f) != 8) goto out; }
    if (!nt[0] || nt[1] < hdr[1] * 0x30u || nt[1] >= 0x1000000u) goto out;
    names = (char *)malloc(nt[1]);
    if (!names || _fseeki64(f, nt[0], SEEK_SET) || fread(names, 1, nt[1], f) != nt[1]) goto out;
    for (i = 0; i < hdr[1]; i++)
        if (!_strnicmp(names + 0x30 * i, name, 32)) break;
    if (i == hdr[1] || !tab[2 * i + 1] || tab[2 * i + 1] > (64u << 20)) goto out;
    b = (uint8_t *)malloc(tab[2 * i + 1]);
    if (b && (_fseeki64(f, tab[2 * i], SEEK_SET) || fread(b, 1, tab[2 * i + 1], f) != tab[2 * i + 1])) { free(b); b = NULL; }
    if (b) *n = tab[2 * i + 1];
out:
    free(names); free(tab);
    fclose(f);
    return b;
}
/* â”€â”€ the stage sound banks â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
 * DOA3 and DOA2U share the .wva bank format: {u32 count, u32 offset[count]}
 * from the bank's start (0 = no wave), each wave a 0x20-byte header
 * {u32 data size, WAVEFORMATEX (0x69 Xbox ADPCM) + samples per block,
 * u32 loop start, u32 loop end} then the data. An SE id 0x40nn plays wave nn
 * of the stage bank (DOA3 keys its two stage slots 0x4000).
 *
 * A stage's bank (its t_env) is DOA2U's env_XX.wva (the ambience and the
 * stage's one-shots) as it is, followed by the footstep waves of DOA2U's
 * game_se.wva that DOA2U plays on the stage's surfaces. Those come from
 * DOA2.xbe's footstep table (PlayFootstepSE 0xE5B60: 0x697A40[fighter] ->
 * short[surface * 8 + index], -1 none; every fighter has the same table,
 * 0x697970), so the bank holds what the player's own disc holds. */
#define X_STEP_TABLES   0x697A40u
/* PlayBodyFallSE 0xE5AD0: g_apBodyFallSETables 0x697B50[fighter] -> short
 * [surface * 6 + type], every fighter the same table (g_awBodyFallSECommon
 * 0x697AB0). Entries 0-4 are one row on every surface, DOA3's default; entry
 * 5, when not -1, is a second sound for the surface (Koku An's snow, surface 8:
 * 84). Those extras go into the bank after the footsteps. */
#define X_FALL_TABLES   0x697B50u
/* DOA3's stage slot buffers (0x946320, 0x97C320) hold 0x36000; d2s.c moves
 * them (0x2D3E80[4] / [5], rollback.486) to buffers of this size: DOA2U's biggest
 * banks with their footsteps are about 0xA3000 (Danger Zone 665,572 bytes) */
#define SE_BANK_MAX     D2S_SE_BANK_MAX
static int16_t s_step_d2[D2S_COUNT][D2S_STEP_SURFACES][8];   /* DOA2U game_se ids */
static int s_step_se[D2S_COUNT][D2S_STEP_SURFACES][8];        /* DOA3 SE ids in the served bank, -1 none */
static int s_steps_ok;
static int16_t s_fall_d2[D2S_COUNT][D2S_STEP_SURFACES];   /* DOA2U game_se id of the surface's second body-fall sound, -1 none */
static int s_fall_se[D2S_COUNT][D2S_STEP_SURFACES];       /* its DOA3 SE id in the served bank, -1 none */

static int read_step_table(void)
{
    uint32_t va = doa2u_xbe_u32(X_STEP_TABLES), fa = doa2u_xbe_u32(X_FALL_TABLES);
    int s, k, i;
    if (!va) return 0;
    for (s = 0; s < D2S_COUNT; s++)
        for (k = 0; k < k_stage[s].nsurf; k++) {
            if (!doa2u_xbe_read(va + (uint32_t)k_stage[s].surf[k] * 16u, s_step_d2[s][k], 16)) return 0;
            for (i = 0; i < 8; i++) s_step_se[s][k][i] = -1;
            s_fall_se[s][k] = -1;
            if (!fa || !doa2u_xbe_read(fa + (uint32_t)k_stage[s].surf[k] * 12u + 10u, &s_fall_d2[s][k], 2)) s_fall_d2[s][k] = -1;
        }
    return 1;
}
static int bank_wave(const uint8_t *d, uint32_t n, uint32_t i, const uint8_t **w, uint32_t *wn)
{
    uint32_t c, o, sz;
    if (n < 4 || i >= (c = rd32(d)) || 4u + 4u * (uint64_t)c > n) return 0;
    o = rd32(d + 4 + 4 * i);
    if (!o || o > n - 0x20u || (sz = rd32(d + o)) > n - o - 0x20u) return 0;
    *w = d + o; *wn = 0x20u + sz;
    return 1;
}
static int build_se_bank(int st, const uint8_t *env, size_t env_n, uint8_t **out, size_t *out_n, char *err, size_t errlen)
{
    uint8_t *se = NULL;
    uint32_t ec, sc, ids[48], nids = 0, k, wn, total;
    const uint8_t *w;
    Out o = { 0 };
    int s, i;
    if (env_n < 4 || (ec = rd32(env)) == 0 || ec > 128) { _snprintf_s(err, errlen, _TRUNCATE, "%s is not a sound bank", k_stage[st].afs_env); return 0; }
    if (!s_steps_ok) { _snprintf_s(err, errlen, _TRUNCATE, "DOA2.xbe's footstep table could not be read"); return 0; }
    if (!(se = read_entry(F_SE))) { _snprintf_s(err, errlen, _TRUNCATE, "game_se.wva could not be read"); return 0; }
    sc = rd32(se);
    for (s = 0; s < k_stage[st].nsurf; s++)
        for (i = 0; i < 8; i++) {
            int id = s_step_d2[st][s][i];
            if (id < 0 || (uint32_t)id >= sc || !bank_wave(se, s_file[F_SE].size, (uint32_t)id, &w, &wn)) continue;
            for (k = 0; k < nids && ids[k] != (uint32_t)id; k++) {}
            if (k == nids) { if (nids == 48 || ec + nids >= 256) continue; ids[nids++] = (uint32_t)id; }
            s_step_se[st][s][i] = (int)(0x4000u + ec + k);
        }
    for (s = 0; s < k_stage[st].nsurf; s++) {   /* the body falls' second sounds */
        int id = s_fall_d2[st][s];
        if (id < 0 || (uint32_t)id >= sc || !bank_wave(se, s_file[F_SE].size, (uint32_t)id, &w, &wn)) continue;
        for (k = 0; k < nids && ids[k] != (uint32_t)id; k++) {}
        if (k == nids) { if (nids == 48 || ec + nids >= 256) continue; ids[nids++] = (uint32_t)id; }
        s_fall_se[st][s] = (int)(0x4000u + ec + k);
    }
    /* header, then env_XX's waves, then the footstep waves, each 4-aligned */
    o_u32(&o, ec + nids);
    for (k = 0; k < ec + nids; k++) o_u32(&o, 0);
    for (k = 0; k < ec + nids; k++) {
        int ok = k < ec ? bank_wave(env, (uint32_t)env_n, k, &w, &wn) : bank_wave(se, s_file[F_SE].size, ids[k - ec], &w, &wn);
        if (!ok) continue;   /* an empty slot stays 0, as in the source bank */
        o_pad(&o, 4, 0);
        if (!o.bad) wr32(o.p + 4 + 4 * k, (uint32_t)o.n);
        o_put(&o, w, wn);
    }
    free(se);
    total = (uint32_t)o.n;
    if (o.bad || total > SE_BANK_MAX) {
        free(o.p);
        for (s = 0; s < k_stage[st].nsurf; s++) { for (i = 0; i < 8; i++) s_step_se[st][s][i] = -1; s_fall_se[st][s] = -1; }
        _snprintf_s(err, errlen, _TRUNCATE, o.bad ? "out of memory" : "the bank is %u bytes, over the stage SE buffers' 0x%X", total, SE_BANK_MAX);
        return 0;
    }
    fprintf(stderr, "[%s] sound bank: %u %s waves + %u footstep and body-fall waves from game_se.wva (%u bytes)\n", k_stage[st].info.tag, ec, k_stage[st].afs_env, nids, total);
    *out = o.p; *out_n = o.n;
    return 1;
}
int doa2u_stage_fall_se(int st, int surface)
{
    int s;
    if (st < 0 || st >= D2S_COUNT) return -1;
    for (s = 0; s < k_stage[st].nsurf; s++)
        if (k_stage[st].surf[s] == surface) return s_fall_se[st][s];
    return -1;
}
int doa2u_stage_step_se(int st, int surface, int index)
{
    int s;
    if (st < 0 || st >= D2S_COUNT || index < 0 || index >= 8) return -1;
    for (s = 0; s < k_stage[st].nsurf; s++)
        if (k_stage[st].surf[s] == surface) return s_step_se[st][s][index];
    return -1;
}
/* rollback.487: a bank's footstep ids follow its env's wave count: kept per
 * env slot (save 1 after a build, 0 restores them for the slot served) */
static const unsigned char *provide(const char *xbox_path, uint32_t *size);
static int s_step_k[F_COUNT][D2S_STEP_SURFACES][8], s_fall_k[F_COUNT][D2S_STEP_SURFACES];
static void var_steps(int st, int k, int save)
{
    if (save) { memcpy(s_step_k[k], s_step_se[st], sizeof s_step_k[k]); memcpy(s_fall_k[k], s_fall_se[st], sizeof s_fall_k[k]); }
    else { memcpy(s_step_se[st], s_step_k[k], sizeof s_step_k[k]); memcpy(s_fall_se[st], s_fall_k[k], sizeof s_fall_k[k]); }
}
int doa2u_stage_variant(int s) { return s >= 0 && s < D2S_COUNT ? s_variant[s] : 0; }
int doa2u_stage_variant_ready(int s, int v)
{
    int vi;
    if (!doa2u_stage_ready(s)) return 0;
    if (v == 0) return 1;
    vi = var_index(s, v);
    return vi >= 0 && s_file[F_VAR + vi * F_PER + F_XPR].size && s_file[F_VAR + vi * F_PER + F_DAT].size;
}
unsigned doa2u_stage_variant_doa2u_id(int s, int v)
{
    int vi = var_index(s, v);
    if (s < 0 || s >= D2S_COUNT) return 0;
    return vi >= 0 ? k_var[vi].doa2u_id : k_stage[s].info.doa2u_id;
}
int doa2u_stage_set_variant(int s, int v)
{
    if (s < 0 || s >= D2S_COUNT || !doa2u_stage_variant_ready(s, v)) return 0;
    if (s_variant[s] != v) {
        uint32_t n;
        EnterCriticalSection(&s_cs);
        s_variant[s] = (int8_t)v;
        LeaveCriticalSection(&s_cs);
        provide(k_stage[s].info.t_env, &n);   /* the footstep ids of the variant's bank from now */
        fprintf(stderr, "[%s] serving variant %d (DOA2U 0x%02X)\n", k_stage[s].info.tag, v, doa2u_stage_variant_doa2u_id(s, v));
        fflush(stderr);
    }
    return 1;
}
static const unsigned char *provide(const char *xbox_path, uint32_t *size)
{
    const char *base = xbox_path, *q;
    int k, st;
    for (q = xbox_path; *q; q++) if (*q == '\\' || *q == '/' || *q == ':') base = q + 1;
    for (k = 0; k < F_COUNT; k++) if (s_file[k].name[0] && !_stricmp(base, s_file[k].name)) break;
    if (k == F_COUNT || (st = s_file[k].stage) < 0 || !s_stage_ok[st]) return NULL;
    EnterCriticalSection(&s_cs);
    {   /* rollback.487: the stage's variant's file (its dat the stage's unless it has its own floor map) */
        int vi = var_index(st, s_variant[st]);
        if (vi >= 0 && (k % F_PER != F_DAT || k_var[vi].floors_all)) k = F_VAR + vi * F_PER + k % F_PER;
        s_conv_floors_all = vi >= 0 && k_var[vi].floors_all;
    }
    if (s_file[k].data && k % F_PER == F_ENV) var_steps(st, k, 0);
    if (!s_file[k].data && !s_file[k].failed) {
        uint8_t *raw = read_entry(k), *cv = NULL;
        size_t cn = 0;
        char err[256] = "could not read it from " DOA2U_HDD_NAME;
        int kind = k % F_PER;
        int ok = raw && (kind == F_XPR ? doa2u_stage_convert_xpr(raw, s_file[k].size, &cv, &cn, err, sizeof err)
                         : kind == F_DAT ? doa2u_stage_convert_dat(st, raw, s_file[k].size, &cv, &cn, err, sizeof err)
                                         : build_se_bank(st, raw, s_file[k].size, &cv, &cn, err, sizeof err));
        free(raw);
        if (ok) { s_file[k].data = cv; s_file[k].n = (uint32_t)cn; if (kind == F_ENV) var_steps(st, k, 1); }
        else s_file[k].failed = 1;
        fprintf(stderr, "[%s] %s: %s%s (%u bytes)\n", k_stage[st].info.tag, s_file[k].name, ok ? "converted" : "conversion failed: ",
                ok ? "" : err, ok ? (unsigned)cn : 0u);
        fflush(stderr);
    }
    LeaveCriticalSection(&s_cs);
    if (!s_file[k].data) return NULL;
    *size = s_file[k].n;
    return s_file[k].data;
}
int doa2u_stage_ready(int s) { return s_ok == 1 && s >= 0 && s < D2S_COUNT && s_stage_ok[s]; }
/* 2026-12-20: DOA2U's efc0.xpr (datahdd.afs; DOA2U loads it at boot and
 * keeps its objects in g_EFCModelDefinitionObjects 0xEB31A0) converted as a
 * stage xpr, once: the effect sprites the stages draw (Aerial Gardens' mist,
 * object 81; Downtown's smoke and dust; Island's and Safari's). NULL if the
 * file is missing or does not convert. */
const uint8_t *doa2u_efc_xpr(uint32_t *n)
{
    static uint8_t *s_cv;
    static size_t s_cn;
    static int s_tried;
    if (!s_tried && s_ok == 1) {
        uint8_t *raw;
        char err[256] = "could not read it from " DOA2U_HDD_NAME;
        s_tried = 1;
        raw = read_entry(F_EFC);
        if (raw && !doa2u_stage_convert_xpr(raw, s_file[F_EFC].size, &s_cv, &s_cn, err, sizeof err)) { s_cv = NULL; s_cn = 0; }
        free(raw);
        fprintf(stderr, "[DOA2U STAGES] efc0.xpr: %s%s (%u bytes)\n", s_cv ? "converted" : "not loaded: ", s_cv ? "" : err, (unsigned)s_cn);
        fflush(stderr);
    }
    *n = (uint32_t)s_cn;
    return s_cv;
}
int doa2u_stage_se_ready(int s)
{
    uint32_t n;
    return doa2u_stage_ready(s) && s_file[s * F_PER + F_ENV].size && provide(k_stage[s].info.t_env, &n) != NULL;
}
/* â”€â”€ Stage Select art (DOA2U's own) â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
 * spStgsel.xpr is DOA2U's Stage Select sprite sheet (DOA2.xbe sprite set 5).
 * All of it is read from the player's DOA2.xbe: its Stage Select table
 * (0x6E22A4, 14 rows of 0x18 bytes: +0xD stage id, +0x10 name sprite,
 * +0x14 preview sprite) has a row for the stage's DOA2U id; a sprite id is
 * set << 16 | index, a set (g_apMenuSpriteSets 0x686698) an array of
 * 12-byte sprites {u16 x0, y0, x1, y1, u32 set << 16 | texture}. The
 * textures are P8, 8-bit indices swizzled, each with its own 256-entry
 * palette (B, G, R, A). */
#define X_STAGE_SELECT_ROWS  0x6E22A4u
#define X_STAGE_SELECT_COUNT 22u   /* 21 rows and Random (the span table {0,16},{16,5},{0,21} in row 0) */
#define X_SPRITE_SETS        0x686698u
typedef struct { unsigned x0, y0, x1, y1, tex; } Sprite;
static int xbe_sprite(uint32_t id, Sprite *s)
{
    const uint8_t *e;
    uint32_t set = doa2u_xbe_u32(X_SPRITE_SETS + (id >> 16) * 4u);
    if (!set || !(e = (const uint8_t *)doa2u_xbe_at(set + (id & 0xFFFFu) * 12u, 12))) return 0;
    s->x0 = e[0] | e[1] << 8; s->y0 = e[2] | e[3] << 8; s->x1 = e[4] | e[5] << 8; s->y1 = e[6] | e[7] << 8;
    s->tex = e[8] | e[9] << 8;
    return s->x1 > s->x0 && s->y1 > s->y0 && s->x1 <= 1024 && s->y1 <= 1024;
}
static unsigned swz(unsigned x, unsigned y, unsigned w, unsigned h)
{
    unsigned r = 0, bit = 0, xb = 1, yb = 1;
    while (xb < w || yb < h) {
        if (xb < w) { if (x & xb) r |= 1u << bit; bit++; xb <<= 1; }
        if (yb < h) { if (y & yb) r |= 1u << bit; bit++; yb <<= 1; }
    }
    return r;
}
/* Texture k of an XPR: its texels and palette, P8 of *w x *h. */
static int xpr_p8(const uint8_t *d, size_t n, unsigned k, unsigned *pw, unsigned *ph, const uint8_t **px, const uint8_t **pal)
{
    uint32_t dbo, q = 12, t = 0;
    if (n < 16 || memcmp(d, "XPR0", 4)) return 0;
    dbo = rd32(d + 8);
    while (q + 12 <= dbo) {
        uint32_t c = rd32(d + q);
        if (c == 0xFFFFFFFFu) return 0;
        if ((c & 0x70000u) == 0x40000u) {
            uint32_t fmt, off;
            if (q + 20 > dbo) return 0;
            off = rd32(d + q + 4); fmt = rd32(d + q + 12);
            if (t == k) {
                uint32_t pq = q + 20, poff, w = 1u << ((fmt >> 20) & 15), h = 1u << ((fmt >> 24) & 15);
                if (((fmt >> 8) & 0xFF) != 0x0B) return 0;
                *pw = w; *ph = h;
                if (pq + 12 > dbo || (rd32(d + pq) & 0x70000u) != 0x30000u) return 0;
                poff = rd32(d + pq + 4);
                if ((size_t)dbo + off + (size_t)w * h > n || (size_t)dbo + poff + 1024 > n) return 0;
                *px = d + dbo + off; *pal = d + dbo + poff;
                return 1;
            }
            t++; q += 20;
        } else if ((c & 0x70000u) == 0x30000u) q += 12;
        else return 0;
    }
    return 0;
}
int doa2u_stage_select_lists(int s)
{
    const uint8_t *span = (const uint8_t *)doa2u_xbe_at(X_STAGE_SELECT_ROWS, 6);
    unsigned r;
    if (s < 0 || s >= D2S_COUNT || !span) return -1;
    for (r = 0; r < X_STAGE_SELECT_COUNT; r++) {
        const uint8_t *row = (const uint8_t *)doa2u_xbe_at(X_STAGE_SELECT_ROWS + r * 0x18u, 0x18);
        if (!row) return -1;
        if (row[0xD] == k_stage[s].info.doa2u_id)
            return (r >= span[4] && r < (unsigned)span[4] + span[5] ? 1 : 0) |
                   (r >= span[2] && r < (unsigned)span[2] + span[3] ? 2 : 0);
    }
    return 0;
}
int doa2u_stage_select_art(int s, uint8_t name_a8[D2S_NAME_W * D2S_NAME_H], uint8_t preview_bgra[D2S_PREV_W * D2S_PREV_H * 4])
{
    const uint8_t *px, *pal;
    uint8_t *x;
    unsigned u, v, w, h, r;
    Sprite nm = { 0 }, pv = { 0 };
    int ok = 0;
    if (!doa2u_stage_ready(s) || !s_file[F_SEL].size) return 0;
    for (r = 0; r < X_STAGE_SELECT_COUNT; r++) {
        const uint8_t *row = (const uint8_t *)doa2u_xbe_at(X_STAGE_SELECT_ROWS + r * 0x18u, 0x18);
        if (row && row[0xD] == k_stage[s].info.doa2u_id) {
            if (!xbe_sprite(rd32(row + 0x10), &nm) || !xbe_sprite(rd32(row + 0x14), &pv)) r = X_STAGE_SELECT_COUNT;
            break;
        }
    }
    /* stages with no row of their own (Miyama: reached through Story; its
     * sprites are in the same sheet, MIYAMA_PORT.md) */
    if (r == X_STAGE_SELECT_COUNT && k_stage[s].info.doa2u_id == 0x12 && xbe_sprite(0x5003Du, &nm) && xbe_sprite(0x5000Eu, &pv)) r = 0;
    if (r == X_STAGE_SELECT_COUNT || !(x = read_entry(F_SEL))) return 0;
    memset(name_a8, 0, D2S_NAME_W * D2S_NAME_H);
    memset(preview_bgra, 0, D2S_PREV_W * D2S_PREV_H * 4);
    /* the name: DOA2U's own strip, whole ("THE AERIAL GARDENS"), at its own
     * size (the user, 2026-12-23: full names; before, some had only their
     * last words and those past DOA3's 149 columns were squeezed). One
     * column left, so the letters end two columns before the strip's end as
     * DOA3's do (147 of 149), and at most 14 rows as theirs. */
    if (xpr_p8(x, s_file[F_SEL].size, nm.tex, &w, &h, &px, &pal) && nm.x1 <= w && nm.y1 <= h) {
        unsigned rows = nm.y1 - nm.y0 < 14 ? nm.y1 - nm.y0 : 14;
        for (v = 0; v < rows; v++)
            for (u = nm.x0; u < nm.x1; u++) {
                unsigned du = u + D2S_NAME_COLS - 1u - nm.x1;   /* (wraps past the left edge: skipped) */
                if (du < D2S_NAME_COLS) name_a8[v * D2S_NAME_W + du] = pal[px[swz(u, nm.y0 + v, w, h)] * 4 + 3];
            }
        ok |= 1;
    }
    /* the preview, at most 128 x 64 */
    if (xpr_p8(x, s_file[F_SEL].size, pv.tex, &w, &h, &px, &pal) && pv.x1 <= w && pv.y1 <= h) {
        for (v = 0; v < pv.y1 - pv.y0 && v < D2S_PREV_H; v++)
            for (u = 0; u < pv.x1 - pv.x0 && u < D2S_PREV_W; u++)
                memcpy(preview_bgra + (v * D2S_PREV_W + u) * 4, pal + px[swz(pv.x0 + u, pv.y0 + v, w, h)] * 4, 4);
        ok |= 2;
    }
    free(x);
    fprintf(stderr, "[%s] stage select art from spStgsel.xpr: %s%s\n", k_stage[s].info.tag, ok & 1 ? "name " : "", ok & 2 ? "preview" : "");
    fflush(stderr);
    return ok == 3;
}

/* DOA2U's small logo (0x9D540, on its menus): "ULTIMATE" (sprite 0x20005, a
 * green glow around black letters on black) and "DEAD OR ALIVE 2" (0x20004,
 * with alpha) over it, both from the same corner. As one image here: the
 * glow's alpha is the brightest texel around it, so that the letters and
 * the gaps in the glow stay as dark over a bright stage as over DOA2U's
 * black, and the black further out is clear. */
int doa2u_stage_logo_art(uint8_t bgra[D2S_LOGO_W * D2S_LOGO_H * 4])
{
    enum { R = 5 };
    static uint8_t top[D2S_LOGO_W * D2S_LOGO_H];
    const uint8_t *px, *pal, *t;
    uint8_t *x;
    unsigned w, h, c;
    int u, v, du, dv, ok = 0;
    Sprite ul = { 0 }, dead = { 0 };
    if (!s_file[F_LOGO].size || !xbe_sprite(0x20005u, &ul) || !xbe_sprite(0x20004u, &dead) || !(x = read_entry(F_LOGO))) return 0;
    memset(bgra, 0, D2S_LOGO_W * D2S_LOGO_H * 4);
    memset(top, 0, sizeof top);
    if (xpr_p8(x, s_file[F_LOGO].size, ul.tex, &w, &h, &px, &pal) && ul.x1 <= w && ul.y1 <= h) {
        for (v = 0; v < D2S_LOGO_H && ul.y0 + v + D2S_LOGO_TOP < ul.y1; v++)
            for (u = 0; u < D2S_LOGO_W && ul.x0 + u < ul.x1; u++) {
                t = pal + px[swz(ul.x0 + u, ul.y0 + v + D2S_LOGO_TOP, w, h)] * 4;
                memcpy(bgra + (v * D2S_LOGO_W + u) * 4, t, 3);
                for (c = 0; c < 3; c++) if (t[c] > top[v * D2S_LOGO_W + u]) top[v * D2S_LOGO_W + u] = t[c];
            }
        for (v = 0; v < D2S_LOGO_H; v++)
            for (u = 0; u < D2S_LOGO_W; u++) {
                uint8_t *o = bgra + (v * D2S_LOGO_W + u) * 4;
                unsigned a = top[v * D2S_LOGO_W + u];
                for (dv = -R; dv <= R; dv++)
                    for (du = -R; du <= R; du++) {
                        unsigned d2 = (unsigned)(du * du + dv * dv), n;
                        if (d2 > R * R || u + du < 0 || u + du >= D2S_LOGO_W || v + dv < 0 || v + dv >= D2S_LOGO_H) continue;
                        n = top[(v + dv) * D2S_LOGO_W + u + du] * ((R + 1) * (R + 1) - d2) / ((R + 1) * (R + 1));   /* fading with the distance */
                        if (n > a) a = n;
                    }
                for (c = 0; c < 3; c++) o[c] = a ? (uint8_t)(o[c] * 255u / a) : 0;   /* drawn times its alpha: back to DOA2U's colour */
                o[3] = (uint8_t)a;
            }
        ok |= 1;
    }
    if (xpr_p8(x, s_file[F_LOGO].size, dead.tex, &w, &h, &px, &pal) && dead.x1 <= w && dead.y1 <= h) {
        for (v = 0; v < D2S_LOGO_H && dead.y0 + v + D2S_LOGO_TOP < dead.y1; v++)
            for (u = 0; u < D2S_LOGO_W && dead.x0 + u < dead.x1; u++) {
                uint8_t *o = bgra + (v * D2S_LOGO_W + u) * 4;
                unsigned a, b, s;
                t = pal + px[swz(dead.x0 + u, dead.y0 + v + D2S_LOGO_TOP, w, h)] * 4;
                s = t[3]; b = o[3] * (255u - s) / 255u; a = s + b;
                if (!s) continue;
                for (c = 0; c < 3; c++) o[c] = (uint8_t)((t[c] * s + o[c] * b) / a);
                o[3] = (uint8_t)a;
            }
        ok |= 2;
    }
    free(x);
    return ok == 3;
}

int doa2u_stage_init(void)
{
    int s, any = 0;
    if (s_ok >= 0) return s_ok;
    s_ok = 0;
    if (!doa2u_stage_imported()) return 0;
    if (!doa2u_xbe_load()) {
        fprintf(stderr, "[DOA2U STAGES] %s cannot be read: the stages are off\n", DOA2U_XBE_NAME);
        fflush(stderr);
        return 0;
    }
    files_setup();
    find_entries();
    s_steps_ok = read_step_table();
    for (s = 0; s < D2S_COUNT; s++) {
        const char *tag = k_stage[s].info.tag;
        if (!doa2u_stage_ground(s)) {
            fprintf(stderr, "[%s] its grounds cannot be read from %s: the stage is off\n", tag, DOA2U_XBE_NAME);
            continue;
        }
        if (!s_file[s * F_PER + F_XPR].size || !s_file[s * F_PER + F_DAT].size) {
            fprintf(stderr, "[%s] %s: %s / %s not found: the stage is off\n", tag, DOA2U_HDD_NAME, k_stage[s].afs_xpr, k_stage[s].afs_dat);
            continue;
        }
        if (!s_file[s * F_PER + F_ENV].size || !s_file[F_SE].size || !s_steps_ok)
            fprintf(stderr, "[%s] %s: %s / game_se.wva / the footstep table missing: the stage is silent\n", tag, DOA2U_HDD_NAME, k_stage[s].afs_env);
        s_stage_ok[s] = 1;
        any = 1;
        fprintf(stderr, "[%s] stage files found in %s (%u + %u bytes)\n", tag, DOA2U_HDD_NAME,
                s_file[s * F_PER + F_XPR].size, s_file[s * F_PER + F_DAT].size);
    }
    fflush(stderr);
    if (!any) return 0;
    InitializeCriticalSection(&s_cs);
    xbox_vfile_set_provider(provide);
    s_ok = 1;
    return 1;
}
