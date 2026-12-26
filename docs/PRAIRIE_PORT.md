# Prairie (DOA2 Ultimate) as a DOA3 stage: research notes and port spec

Follows [STAGE_IMPORT_GUIDE.md](STAGE_IMPORT_GUIDE.md) and the shape of
[RAYHOUSE_PORT.md](RAYHOUSE_PORT.md). The multi-area model is
[KOKUAN_PORT.md](KOKUAN_PORT.md). This is a research-complete port spec; nothing is
implemented yet. The Prairie-only DOA2U functions and tables named here are renamed and
commented in the DOA2.xbe Ghidra project (`Prairie_*`, `g_..Prairie..`; see "Ghidra
changes"). Shared functions were not re-plated; their findings are in this file.

Prairie is a grass plateau on a hillside with six grounds (`SubStageID` 0-5):

* the plateau on top (area 0), where every fight starts;
* two slopes (areas 4 and 5) that a fighter tumbles down;
* two middle grounds (areas 1 and 2);
* the valley floor (area 3), a dead end.

A fighter knocked or thrown off the plateau lands on another ground and the fight goes
on there. It is the biggest multi-area stage in DOA2U after Great Wall. Most of the work
is the area machinery. The effects are grass, clods, dust, rolling stones, swaying trees,
breakable props and occluder fades.

**No DOA3 stage is set at the same place.** DOA3's rows (0x29C960) have no grassland or
hillside stage. Prairie therefore adds a whole new stage, not a variant. Its mechanics are
closest to DOA3's own multi-area stages: Lorelei (StageMode 0-4, in-file areas) and Lost
World (a drop to a lower ground).

## Status

**Core (rollback.487, STAGE_IMPORT_GUIDE.md 23): built, but multi-tier work is PAUSED (the user, 2026-12-08), and nothing below is tested in a fight.** Built: up to 9 areas, the real area held host-side (`d2s_area`) while the tier byte stays 0 / 1, the per-area height scale (`g_d2s_hscale` in 0xDBE20 / 0xDBFF0 / 0xDC0E0). DOA2U's 0x21 cliff edges can map to DOA3's 0xE stage-fall-throw edge in the AreaDef; the default is off while paused. Multi-area data goes in `D2STiers` through `d2s_tiers_set` (next area, fall damage, landing, scripted fall shots, jump anchors, fall edges, stairs, immediate switch). Ready too: 6 areas and the scale of 512 (no grid rescale).

| Step | State | Where |
|---|---|---|
| 1 Files, T: names, a DOA3 id in 0x4E-0x5D, file row | not started | d2s.c, doa2u_stage.c |
| 2 Ground, walls, floor (converter): six areas, an 8-section LNK dat | not started. **Needs D2S_AREAS >= 6**, and the converter must honour HeightScaleFactor 512 (areas 3-5). **Areas 4 and 5 do not fit DOA3's fixed 1/1024 height scale** (below) | doa2u_stage.c, doa2u_stage.h, gen hand edits |
| 3 Stage Select row (singles only), art, flyby (script 0x0E); reverb 60 / 134; lights, fog | not started | d2s.c |
| 4 Sound: env_PR.wva (15 waves, 437,296 bytes) + 14 SE records / 15 emitters | not started. **Needs SE_RECS >= 14, SE_EMS >= 15, and a bank over 0x36000** (shared core) | d2s.c |
| 5 Stage code: the effect inventory below | not started | new prairie.c |
| 6 Props: 3 (area 0) + 2 (area 1) swaying props; 5 breakables (area 3) | not started | prairie.c, d2s props |
| 7 Wall breaks | none (the area 3 breakables are props, not walls) | |
| 8 Danger zones: no QueryStageBoundaryAndDangerWalls case. The falls are the area transitions (DOA3's DetectStageFall, a host tier switch, the stair rule) | not started | prairie.c, recomp_manual.c |
| 9 Replays | not started; the area, the break bits and the SE bits are per-frame state | prairie.c |
| 10 Online | off (as the other imported stages) | |

## 1. Identity

| | |
|---|---|
| STAGE_ID | `STAGE_ID_PRAIRIE` **0x1F**, six areas (`SubStageID` 0-5), not linked to another stage id (CompanionStages 0x695978[0x1F] = 0xFF) |
| Files | `StageFileIDs` 0x693C30: 720 / 721 = datahdd.afs partition 1 entries **182 / 183**: `stage_PR.xpr` 5,984,256 bytes, `sPR_dat.bin` 235,904 bytes |
| Ambience bank | 0x693D90 + 0x1F * 2 = file 1376 = `env_PR.wva` (datahdd.afs 402), 15 waves, **437,296 bytes** |
| Callbacks | `StageDrawFuncTables[0x1F]` (0x6E2F78 + 0x1F * 0xC, via 0x77A5A4): `Prairie_Init` 0x216F00, `Prairie_UpdateAndDraw` 0x217230, `Prairie_Lifecycle` 0x211440 |
| Code | 0x20D560-0x21744F: 97 functions (0x20D770 `StageMath_HeapSortByKey` is shared). The ground setups are 0x141120-0x141580 |
| Props | prop interface table 0x6E3360 + id * 4. Prairie's slot 0x6E33DC -> 0x77B680 = {`Prairie_GetPropCount` 0x20F990, `Prairie_GetPropCollider` 0x215B10, `Prairie_IsPropDisabled` 0x20F9C0, `Prairie_OnPropImpact` 0x20F9F0} |
| Footsteps | `StageSurfaceSE_Prairie` 0x2163D0 (from `GetStageSurfaceType` 0x14A4C0): floor 8 -> surface 9 (grass), else 5. Area 4 is always 9 |
| Reverb | rooms **60 / 134** (0x6E3128 + 0x1F * 8: room, slow-motion room). There is no per-area room: `GetStageSlowMotionReverbRoom` 0x14A140 takes the row's second room. Prairie's code sets no reverb |
| Stage SE row | 0x7AD248 + 0x1F * 12 = {11, 16, 16}: records **207-220** (14), emitters **307-321** (15) |
| Flyby | 0x63FC90 + 0x1F * 8 -> list 0x63FC50, 1 entry (script 0x0E) |
| Start positions | 0x693230 row {0x1F, 1, 0x693130}: centre (0.61, 0.45), angle 0xECCC, distance 2.0 (area 0) |
| Transition row | TransitionDefinitions 0x6A7E98, Prairie's row 0x6A7F7C: type **2** (in-file area switch), extra 0, drop 0, the same as Koku An's |

## 2. Reachability (which modes reach which area)

* **Stage Select:** row **0** of DOA2U's table 0x6E22A4 (+0xD = 0x1F; name sprite
  0x50038, preview 0x5000A in set 5, spStgsel). The spans are {0, 21} (every mode but
  Tag / Team), {0, 16} and {16, 5} (Tag / Team). Row 0 is in the first two only:
  **singles only, not on the Tag / Team list.**
* **Random:** in the singles pool 0x692BD0 (21 ids). Not in `RandomTagStages` 0x692BC8 =
  {9, 0x37, 0x38, 0x33, 0x36}.
* **Story** (`StoryModeDefs` 0x692658, 7 entries of 12 bytes per story, stage at +6;
  `CharacterIDToStoryID` 0x6959C0):
  * story 1 (character 1), fight 2;
  * story 6 (character 6), fight 2;
  * story 8 (character 8), fight 5;
  * story 10 (character 0xC), fight 2.

  Prairie is in no equivalence group of `RandomizeStageList` (0x693360).
* **Areas 1-5 are reached only by falling** from area 0, or from another area, during a
  fight. No mode starts a fight on them. A later round starts in the area where the last
  round ended. `SubStageID` is kept, and `Prairie_Init` and `SetupFloorAndWalls` build the
  current area's ground. This is the same as Koku An's courtyard (DOA3's tier is kept).
* **DOA3:** add the new id to the singles rows only (rows 0-8 of 0x29C960, through
  `g_stage_rows`). Add it to DOA3's singles Random pool. Leave it out of the Tag lists
  and the Tag pools (0x3034B8 / 0x3034D0 / 0x30E3C8). The Story / Time Attack pool
  0x303488 is optional (STAGE_SELECTION_AND_REPLAY.md). In DOA2U Prairie is a Story
  stage, so the user decides.

## 3. Ground (the dat)

### 3.1 The six areas

Each area has its own ground setup. All of them write `Ground::Data` (block 0) and set
0xE0D64C = 0, so no cell is a hole (0xE000).

| Area | Setup (DOA2.xbe) | Cell | **HeightScale** | RefY | x range | z range | Cells | Walls | Dat section |
|---|---|---|---|---|---|---|---|---|---|
| 0 plateau | `Prairie_ApplyGroundArea0` 0x141120 | 0.5 | 1024 | -1.765 | -24.5..27 | -23.5..22.5 | 0x68 x 0x5D | 0x32 | 0 (0x20) |
| 1 lower meadow (south) | `Prairie_ApplyGroundArea1` 0x141200 | 0.5 | 1024 | -7.043 | -48..37 | -52..21 | 0xAB x 0x93 | 0x4C | 1 (0x4FB0) |
| 2 ledge (north) | `Prairie_ApplyGroundArea2` 0x1412E0 | 0.5 | 1024 | -7.152 | -44.5..38.5 | -22.5..49.5 | 0xA7 x 0x91 | 0x44 | 2 (0x11A1C) |
| 3 valley floor (west) | `Prairie_ApplyGroundArea3` 0x1413C0 | 0.5 | **512** | -12.416 | -52..3.5 | -32..36 | 0x70 x 0x89 | 0x87 | 3 (0x1DCB4) |
| 4 south slope | `Prairie_ApplyGroundArea4` 0x1414A0 | 0.5 | **512** | -5.617 | -31..32.5 | -35.5..10 | 0x80 x 0x5C | 0x1B | 4 (0x25F38) |
| 5 west slope | `Prairie_ApplyGroundArea5` 0x141580 (the switch default) | 0.5 | **512** | -11.283 | -36.5..16 | -14..33.5 | 0x6A x 0x60 | 0x1A | 5 (0x2BD6C) |

* `SetupFloorAndWalls` 0x143B10 calls the setups at 0x143D1F-0x143D51. `Prairie_Init`
  also calls them:
  * `Prairie_CreateGrassTufts` 0x211BB0 samples areas 0 and 1;
  * `Prairie_CreateAlphaList` 0x214CF0 samples area 3.

  The host can sample the DOA2U grounds itself (doa2u_stage.c keeps them).
* The dat has **8 sections** at 0x20, 0x4FB0, 0x11A1C, 0x1DCB4, 0x25F38, 0x2BD6C, 0x30F0C
  and 0x3680C:
  * sections 0-5 are the area grounds, each {grid, wall vertices, wall definitions, end};
  * section 6 is "apv\0", the vertex animation. It is relocated by 0x602F0, instanced by
    0x5DA10 in `Prairie_ApplyRenderFlags` 0x211200 into 0xE3AEC0 / 0xE3AEDC + slot *
    0x38, and used by the morph trees;
  * section 7 is "PVX\0" "0100" with 0x17 entries: the occluder volumes of
    `Prairie_ProcessOccluderFades` 0x214960.

  The LNK output needs all 8: `out_n` 8, `out_src` {-1, -2, -3, -4, -5, -6, 6, 7}. The
  stage code reads sections 6 / 7 from +0x10 + 4k. `StageDef.out_src[8]` is exactly
  full.

### 3.2 Where each area is (the playable cells)

| Area | Playable x / z | Floor values (cells) | Ground y (playable) | Notes |
|---|---|---|---|---|
| 0 | -7..5.5 / -6.5..6 | 8 x516 (grass), 15 x9156 | -0.01..0.82 | a round plateau about 12.5 across |
| 1 | -13..1.5 / -23.5..-11 | 8 x477, 15 | -5.31..-4.00 | under area 4's slope foot |
| 2 | -10.5..3.5 / 8.5..20.5 | 0 x393, 8 x92, 15 | -5.13..-3.91 | north of the plateau |
| 3 | (x -52..3.5 grid) | 0 x1396, 15 | -11.30..-9.10 | the bottom; widest ground |
| 4 | -8..5.5 / -19.5..-1.5 | 0 x440 (the slope, 0.80 down to -4.34), 6 x24, 7 x165 (the foot, -4.5..-4.0) | -4.52..0.80 | slope from the plateau's south rim down to area 1 |
| 5 | -22..-5.5 / 3..16 | 0 x290 (the slope, -4.39 down to -9.92), 6 x14, 7 x126 (the foot, -10.1..-9.2) | -10.11..-4.39 | slope from area 2's west side down to area 3 |

**Floors 6 / 7 are the slopes' feet.** `HandleStageFallThrowMoves` 0x10EBE0 ends a
fall-throw tumble there (section 5), and the stair rule switches areas there.

### 3.3 Height scale (shared-core blocker)

* DOA2U's `SampleHeight` 0x146E90 divides by each ground's `HeightScaleFactor`.
  doa2u_stage.c's `replay_ground` ignores that field, and `ground_y` divides by 1024.
* DOA3 multiplies by a fixed constant, MEMF(0x2511BC) = 1/1024. The readers in gen are
  `sub_00082220`, `sub_000DBE20`, `sub_000DBFF0` and `sub_000DC0E0` (with their
  fragments 0xDC005 / 0xDC12A). combat_debug.c has host copies.
* With 12 bits at 1/1024, a ground can span at most 4.0 between its lowest and highest
  cell:

| Area | Playable 12-bit range (/512) | Span | Fits 1/1024 after a rebase? |
|---|---|---|---|
| 3 | 58..1188 | 2.2 | **yes**: double the values (116..2376). The 101 cells over 0xFFF are outside (15) and can be clamped |
| 4 | 51..2773 | 5.3 | **no** |
| 5 | 87..3018 | 5.7 | **no** |

* The plan is a guest float that the host sets per area: 1/1024 normally, 1/512 on
  Prairie areas 4 and 5. Gen hand edits at the readers above take it in place of
  0x2511BC. First check that 0x82220 reads ground heights, not some other 1/1024 use.
* Area 3 is converted to 1/1024 (doubled and rebased). The converter's `AreaDef` needs a
  scale field, and `ground_y` must use it (it is also used to cut walls).

### 3.4 Wall types

Heights are over the ground along the wall (the guide's method, 9 samples here).

| Type (DOA2U) | Area: count, height | Role | DOA3 |
|---|---|---|---|
| 0x16 | 0: 20 (0.08-0.20); 1: 3 (0.16-0.84) | **pass-through edge**: a fighter knocked through the air passes (`ClassifyWallSplatOnWallHit` 0x103E30: 0x16 / 0x21 with FUN_00102DA0 -> WallSplatState 3). Area 0's west and north rim (angles 64-229 deg, math convention), area 1's west rim | **0xE** (DOA3's pass-through, as Koku An's 0x16) |
| 0x21 | 0: 3 (south rim, -0.15-0.08); 2: 1 at (-8.7, 12.5) | **ledge**: pass-through like 0x16, and the wall that turns a throw into its fall variant (`CheckStageFallThrow` 0x10BEC0, `g_awStageFallThrowMoves` 0x4417F0) | **0xE**: DOA3's `CheckStageFallThrowRequirement` 0xA96A0 kind 0 wants a 0xE wall within reach |
| 0x10 | 0: 11 (east rim); 1: 35; 2: 10; 3: 39 | solid, no splat | 8 |
| 0x1A | 0: 5; 1: 18; 2: 8 | always low (bend over) | 0x14 |
| 0x17 | 1: 2 (1.48-1.55); 2: 34 (0.32-2.44, 10 low / 20 full); 3: 70 (0.13-3.0, 13 low / 50 full) | height-checked | CUT at 1.2 (0x14 / 10) |
| 0x1C | 3: 2; 4: 15 (0.27-5.53); 5: 14 (5.3-11.1) | solid, no splat (as Island) | 8 |
| 0xFE | all areas | outer bound | 0xFE |

* Prairie has no fall-over walls (0x14 / 0x15 / 0x26), no 0x1F / 0x20 and no props of
  type 0x22.
* The east rim of area 0 is solid (0x10 / 0x1A). Every way off the plateau is to the
  west, north or south.

### 3.5 Converter rows (suggested)

* Floors: 8 -> 0 (plain ground; the footsteps keep reading 8 from `s_floor2u`), 15 -> 8
  (DOA3's outside / danger floor), 0 kept.
* Floors 6 / 7 (the slopes' feet): keep **6 / 7 for DOA2U's tests** in `s_floor2u`. In
  DOA3, 7 is a damage floor and 6 slips, so map both to 0. The host's stair rule
  (section 5) reads `s_floor2u`, not DOA3's material.
* Walls as in 3.4.

## 4. Effect inventory

### 4.1 Init (`Prairie_Init` 0x216F00) and Lifecycle (`Prairie_Lifecycle` 0x211440)

| DOA2U | What it does | Port |
|---|---|---|
| `Prairie_CarveWorkBuffers` 0x210D50 | work pointers carved from StageDataAddresses[slot][2] + 0x18100..0x2DF00 and [0] + 0x40000 / + 0x58000 (0xE3AEA4, 0xE3AFA4, 0xE3AFB0, 0xE3AFE0, 0xE39820, ...) | host-side buffers in prairie.c |
| `Prairie_InitProps` 0x213CC0 | 5 prop records from 0x77ACDC (7 dwords each) into 0xE3AC40 | d2s props |
| `InitStageChainObjects` 0x7662D0 (shared) | chain objects | shared chain helper (0x263EC0 / 0x264010) |
| 0x276910 (shared) | lens flare init | shared lens flare (Miyama, Island) |
| 0x26F1D0 (shared) | the bone-ground particle system's init (see 4.2) | shared |
| `Prairie_CreateGrassTufts` 0x211BB0 | area 0: 126 cells x 8 tufts; area 1: 101 x 7; heights sampled on those grounds | prairie.c (host sampling) |
| `Prairie_CreateAlphaList` 0x214CF0 | the depth-sorted alpha list 0x77B52C on area 3's ground | prairie.c |
| 0x216030 | cutscene setup | left out (cutscenes) |
| `Prairie_CreateMorphRuntime` 0x216A60 | `PrepareMorphBlockRuntime` for the 3 morph trees (apv section 6) | **DOA3 has no morph runtime** (Aquarium doc): host CPU morph or a vertex-buffer write |
| `Prairie_ResetBreakables` 0x215500 | area 3 break state | prairie.c |
| the area's ground setup | the last call in Init | `d2s_set_area` |
| `Prairie_ApplyRenderFlags` 0x211200 (Lifecycle msg 1) | render flags (list 0x77AB70, objects 0x4E-0x57, ...); the apv animation | d2s render flags |

### 4.2 Every frame (`Prairie_UpdateAndDraw` 0x217230)

| # | DOA2U | What it does | Areas | Port |
|---|---|---|---|---|
| 1 | `Prairie_SyncReplayState` 0x216420 | replay / net record: +0x44 the area-3 break bits (5 broken + 5 pending, `Prairie_ApplyBreakBits` 0x2110F0 / `Prairie_PackBreakBits` 0x211140), +0x46 the area 0/1 prop-hit bits (`Prairie_ApplyPropHitBits` 0x2111D0), +0x48 / +0x4A the fall SE bits 0xE3AFA8 / 0xE3AFAA. On +0x87 / a replay start it resets 0x215500, 0x20D990, `Prairie_ResetRollingStones` 0x20FA50, `Prairie_ResetFootBoneHistory` 0x20D910, `Prairie_StopStageSounds` 0x20D5E0 (SEs 312-319, records 219 / 220) | all | section 7 |
| 2 | `Prairie_ProcessFallSoundTriggers` 0x210DE0 | per area, SE trigger bits from the stage-fall reaction moves (FUN_0010BB40) and the fall throws (FUN_0010BA60). Records from 0x77A588 [7] = 0xD6, 0xD8, 0xDC, 0xD5, 0xD9, 0xD7, 0xDA. Area 1: 0xD6; area 3: 0xD8, and 0xDC for the other fighter's jump when the previous area (0xE3A2DA) is 0; area 4: 0xD5, and 0xD9 for a fall throw with the other fighter grounded and y < 0.5; area 5: 0xD7 / 0xDA under y -4.5 (Bass -4.8) | 1, 3-5 | prairie.c, played through d2s SE records |
| 3 | area change | saves the previous area in 0xE3A2DA; occluder counts per area from 0x77AD64; area 5 entry runs 0x20FA50 | all | prairie.c |
| 4 | matrices | 0xE397E0 = world + (0, 1, 0); 0xE39320 = billboard | | d2s |
| 5 | draw budget 0x116AC0 (shared) | < 0x385 / < 0x259 sets 0xE3AFCC / 0xE3AFCD (morph trees, UV scrolls) | | shared helper |
| 6 | `Prairie_ProcessWind` 0x20E280 | wind, 0x26BB80 (shared; Yozakura ported it) | | shared |
| 7 | `Prairie_ApplyAreaRenderMode` 0x20D590 | FUN_000622F0(0, 3, 0) on areas 0/1, (1, 3, 0) on 2-5 | | 0x622F0 (on, frames, 0) fades the fighters' shadows (0x854DA8, read by 0x62520; found for Safari, `shadows_frame` in safari.c) |
| 8 | `Prairie_ProcessOccluderFades` 0x214960 | 23 fade groups (0x7768E4) from the PVX volumes (section 7) with 0x14B400 / 0x14B4D0 / 0x14B5E0 (shared floor-type / occluder-line / near-plane tests); camera state 6 makes all opaque. 0x214A0A is a mis-split fragment of it. During the other fighter's jump, area 3 holds groups 6 / 0xD (from area 0) or 0xB / 0xC (from area 1) at 1 | all | prairie.c (the PVX section from the dat) |
| 9 | `Prairie_ProcessAnimations` 0x216870 | `Prairie_ProcessSoundTriggers` 0x2166E0 (records 211-220; the Bass throw 0x178 on floor 8 / area 4 triggers 219); `Prairie_RecordFootBones` 0x212F00 (10-frame foot-bone history 0xE3A2E0); UV scrolls 0x286620 (shared) on objects 300 / 0x130 / 0x134 and 0x138-0x15C when 0xE3AEBC == 0 and 0xE3AFCD; chain objects `Prairie_ProcessChainObjects` 0x20D660 (lists 0x77B3A8 by area); morph trees `Prairie_ProcessMorphTrees` 0x2147C0 (3 objects, state machine 0x77B4F8, `ApplyMorphBlock`) | all | prairie.c; UV scroll and chains shared; morph needs host work |
| 10 | `Prairie_ProcessPropFades` 0x214550 | the props' camera fades (`Prairie_FadePropsByCamera` 0x213D30; cutscene 6 special case) | 0, 1 | prairie.c |
| 11 | lens flare 0x2775B0(0x77B700) (shared) | flare visibility | | shared |
| 12 | `Prairie_DrawScenery` 0x2114A0 | list 0x77A5B0 (0x53 entries, 8 bytes: object, area-exclude bytes, 16 draw modes using products of the fade groups), 0x77A848 (10, opaque), 0x77A898 (0x59), the sky object 0x3D4 at 0x77AB60. Uses 0x288C00 (cutout, 0x702), 0x2890F0 (flagged), `Prairie_DrawObjectFaded` 0x20D560 | all | prairie.c |
| 13 | `Prairie_DrawProps` 0x2170A0 | areas 0/1: `Prairie_DrawPropsUpper` 0x2145B0 (with `Prairie_LatchPropHitFlags` 0x20E5A0, `Prairie_ProcessPropShake` 0x20E5D0); areas 2-5: `Prairie_DrawPropsLower` 0x214710 | all | prairie.c |
| 14 | `Prairie_ProcessGroundParticles` 0x2169F0 | areas 2 / 3: the shared bone-ground particle system 0x26D7D0 / 0x26EF50 / 0x26DD60 / 0x26E5B0 (also used by Great Wall, Safari, Suspension Bridge); every area: foot dust `Prairie_SpawnFootDust` 0x214270, `Prairie_MoveDustPuffs` 0x20DB90 (pool 0xE3AFE0, 32; `Prairie_SpawnDustPuff` 0x214060) | all | prairie.c; the shared system is a port of its own (first user pays) |
| 15 | `Prairie_DrawBreakables` 0x215140 | area 3's 5 breakables with camera fade | 3 | prairie.c |
| 16 | cutscenes 0x53 / 0x35 / 0x36 | 0x216190, 0x210590, 0x210190, 0x2106B0, 0x210C00, 0x210AA0, 0x210B40, 0x2107C0, 0x210930, 0x210550 | | left out |
| 17 | `Prairie_DrawMorphTrees` 0x20E830 | 3 morph trees when 0xE3AFCC | | host morph |
| E1 | `Prairie_ProcessArea3Effects` 0x216660 (extra effect 1) | area 3 only, lights saved / applied: `Prairie_ProcessBreakables` 0x215AD0 -> `Prairie_SpawnBreakDebris` 0x20F330 / `Prairie_BreakAreaProp` 0x215570 (75 debris + 15 x 3 pieces, SE record 212, records from 0x77AD80, `Prairie_InitDebrisPiece` 0x20F440); `Prairie_MoveBreakPieces` 0x2157B0; dust 0x20F7E0 / 0x20F840 / 0x20F8F0 (24); `Prairie_DrawBreakDebris` 0x20F5B0 | 3 | prairie.c |
| E3 | `Prairie_DrawInstanceLists` 0x217100 (extra effect 3) | `Prairie_DrawGatedInstanceLists` 0x20EBA0 (lists gated by 0x766440 + k * 6); `Prairie_DrawAlphaList` 0x214E00 (sorted by `Prairie_SortAlphaList` 0x20E9F0); `Prairie_DrawAreaInstances` 0x20F0E0; grass 0x212A60 / 0x2121A0 (area 0) and 0x212CB0 / 0x2125F0 (area 1) with an LOD budget by camera height, 0.2 fades, drawn with 0x2890F0; `Prairie_ProcessStones` 0x216ED0 (areas 3 and 5: `Prairie_SpawnStonesFromFighters` 0x216D10 in area 5 (1 in 12 frames per foot bone of a stunned / thrown / held fighter), `Prairie_MoveRollingStones` 0x216C10 (32 stones bouncing on the ground, `Prairie_SpawnRollingStone` 0x215C40), `Prairie_MoveStoneDust` 0x20FB20 / `Prairie_SpawnStoneDust` 0x215DC0 (64 puffs), draws `Prairie_DrawRollingStones` 0x20FA90 / `Prairie_DrawStoneDust` 0x210110); kicked clods on floor 8 0x213AE0 / 0x213130 / 0x213550, moved by `Prairie_MoveClods` 0x213890, drawn by `Prairie_DrawClods` 0x20D9F0 (0x287F10 instanced, objects 0x77B490); puffs 0x20E1E0 (objects 0x59 in areas 0/1/4, 0x3B elsewhere) | all | prairie.c; 0x287F10 instanced draw shared |
| E5 | `Prairie_DrawLateEffects` 0x211460 (extra effect 5) | `Prairie_DrawPropsTransparent` 0x20E690; lens flare draw 0x276EE0(0x77AB70, 0x77B700) | | prairie.c, shared flare |

**Props.** `Prairie_HandlePropImpact` 0x20E390 runs when a fighter hits an area 0/1
prop. It plays SE record 211 at the prop. It shakes the prop in the direction of
`g_anThrownWallAngle`, and gives a chain impulse 0x263FC0 / 0x264770 on object 0x18
(area 0) or 0x19. A 0x78-frame state machine (0x20E5D0) follows. The props are swaying
props, with radius 3.0 / 2.0 and hit flag 0xE3AC5C. Map them onto `d2s_prop_reaction`
(Lost World's case) only if the user wants a reaction. DOA2U gives them no fall or splat
of their own.

## 5. Transitions (the areas and how a fighter moves between them)

### 5.1 The area graph (DOA2U code)

* **`GetNextTransitionID` 0x1441B0** (twin 0x144840), Prairie's case on the current
  TransitionID:

| From TransitionID (area) | Next TransitionID | Next area (`SetupSubStage` 0x144660: SubStageID = TransitionID, 6 -> 3) |
|---|---|---|
| 0 (plateau) | `StageTransition_SelectByDirection` 0x210CF0(x, z): FixedAtan2(z, x) in (0x5000, 0xA000), i.e. west (112-225 deg, math convention) -> **3**; else z >= 0 (north) -> **2**; else (south) -> **4** | 3, 2 or 4 |
| 4 (south slope) | 1 | 1 |
| 1 (lower meadow) | 6 | 3 |
| 2 (north ledge) | 5 | 5 |
| 5 (west slope) | 3 | 3 |
| 3, 6 (valley) | none | (dead end) |

* Paths:
  * 0 -> 4 -> 1 -> 3 (south);
  * 0 -> 2 -> 5 -> 3 (north);
  * 0 -> 3 (west, the long drop of about 10).
* **Stair transitions:** `IsStairTransition` 0x101D60 is true for Prairie's
  TransitionID 4 and 5, the two slopes.

### 5.2 What moves a fighter

1. **A stage fall** (DOA2U `DetectStageFall` 0x107FD0 = DOA3 0xA77B0). A fighter knocked
   or thrown through a pass-through edge (0x16 / 0x21, WallSplatState 3) with all nine
   skeleton probes over the outside floor 15, a wall near (+0x55 = 0xF), sets
   InStageFall. `ProcessStageTransition` 0x108200 then switches areas (type 2, drop 0)
   once the faller is down. There is no Prairie case in `CheckKokuAnFallNearWall`
   0x1019F0.
2. **The stair rule** (0x108200, TransitionState 0/1). In a stair area (4 or 5), the
   switch happens at once (`FUN_00102DC0`). Each fighter more than 1.0 above the new
   ground there starts `BeginAirborneStageFall`.
3. **Fall throws at a ledge** (`CheckStageFallThrow` 0x10BEC0). A throw in
   `g_awStageFallThrowMoves` 0x4417F0 (30 rows of 0xE shorts, two per fighter:
   {fighter, 0x7F, throw, fall move, landing, second landing, floats}) becomes its fall
   variant when a 0x21 wall is within reach. The fighters are placed by the anchor
   table 0x69EED8 (`FUN_000F37D0` + `FUN_000F4AD0`, the nearest entry):
   * row {0x1F, 4} 0x43E458: 4 entries, area 0's south rim (-1..-2.2, -6.75..-8.9),
     y 0.6 -> -0.98;
   * row {0x1F, 5} 0x43E4D8: 4 entries, area 2's west ledge (-8.5..-11.9, 10.5..13.8),
     y -4.5 -> -6.2.

   With a fall move, `HandleStageFallThrowMoves` 0x10EBE0 samples the ground ahead and
   behind on that move. At floor 6 / 7 (the slope's foot) it switches to the landing
   move. On a stair transition (4 / 5), when **both** fighters are on 6 / 7, it calls
   the area switch (`FUN_00102DC0`).

   So: a throw off the south rim tumbles both fighters down area 4 and switches to
   area 1 at the foot. A throw off area 2's ledge tumbles down area 5 to area 3.
4. **The other fighter's jump** (`StartStageTransitionJump` 0x1027B0 = DOA3 0xA6F80;
   `IsStageTransitionJumpMove` 0x102190). `GetStageTransitionAnchor` 0x14B010 has **no
   Prairie case**: the jumper starts where it stands and aims at the faller's landing
   (AirTargetPositions).

### 5.3 Shared rules that name Prairie

| Rule | DOA2U | Prairie | DOA3 |
|---|---|---|---|
| Secondary fall-over group (a thrown / held fighter at a wall: prop impact only, no splat) | `CheckSecondaryFallOverStage` 0x101C00: 3, 0xD, **0x1F**, 0x30, 0x31, (0x13 in sub 1), every area | yes | DOA3's group 0x37 / 0x40 / 0x43 / 0x4C in 0xA7990 / 0xA8B10 / 0xABA50: `d2s_secondary` must answer yes for the new id in every area |
| Danger-stage group (GroundSlamType 2 kept near a 0x14 / 0x15 / 0x26 wall; state 4 kept) | FUN_00101B10 (from `ProcessWallSplatAndSlamEffects` 0x107B60) | yes | Prairie has no 0x14 / 0x15 / 0x26 walls, so the test is never met. Nothing to port; do **not** approve the id in 0xABAE0 |
| Over-the-wall fall allowed | `IsStageFallOverWallAllowed` 0x101B80 | **no** | leave 0xABAE0 / 0xABB80 alone |
| Fall edges / move boundaries | `QueryStageBoundaryAndDangerWalls` 0x105380 | **no case** | nothing |
| No stage-fall throws | `CheckStageFallThrowRequirement` 0x104310 (0x28; Koku An sub 0) | not excluded | DOA3 0xA96A0 as is |
| Low-wall splat by height | `IsLowWallSplat` 0x1062E0 | 0x17 by height, 0x1A always | the CUT mapping |

### 5.4 Camera and fade

* **Camera.** DOA2U state **0x1B** (`ProcessScriptedStageCamera` 0x32A90) takes a shot
  from 0x64A560 ({script, keyframes, stage, TransitionID, fighter}, 20 bytes). Prairie's
  rows:
  * two generic shots per TransitionID **2, 3, 4, 5, 6** (0x64AD44-0x64ADF8, scripts
    0x648C58-0x648FB8);
  * fighter-specific shots for fighters 4 and 0x11 on TransitionID 2 / 3 / 6
    (0x64A5EC-0x64A614, 0x64A844-0x64A86C; scripts 0x649E40 / 0x649EA0 / 0x649F00).

  **TransitionID 1 (area 4 -> 1) has no shot**: the camera follows the stair switch.
  Use Koku An's `nk_fall_camera` (DOA3 0x21DD0) with Prairie's shots.
* **Fade.** There is no screen fade. The occluder fade groups hide scenery on the camera
  side. During a jump into area 3 they are pinned per the previous area (4.2 #8).

### 5.5 Damage and round state

* **Damage** comes from the fall moves and landings (the stage-fall reaction moves
  0x234-0x23A, `FUN_0010BB40`; the throw rows' fall and landing moves). Prairie adds
  none of its own. DOA3 keeps its own damage for its falls, as on Koku An.
* **Round state.** `SubStageID` / TransitionID carry over to the next round (4.1: Init
  rebuilds the current area). The previous area 0xE3A2DA and the break bits persist.
  DOA3's tier is kept between rounds (Koku An). The host must also keep its area.
* **The replay of a fall.** DOA3's replays re-run the fight, so the fall happens again.
  The host must restore the area of the round's start at the replay's start (section 7).

### 5.6 Mapping onto DOA3 (rule: feed DOA3's mechanism DOA2U's data)

| DOA2U piece | DOA3 mechanism | Port |
|---|---|---|
| Pass-through edges 0x16 / 0x21 | 0xE, `ClassifyWallSplatOnWallHit` 0xA8EC0 + 0xA6D90 (state 3) | convert both to 0xE |
| Danger floor 15, DetectStageFall | `ProcessFighterWallContacts` 0x93210 (+0x51 = 0xF on floor >= 8), `DetectStageFall` 0xA77B0 | floor 15 -> DOA3 8 (as Koku An) |
| The switch (type 2 row) | `ProcessStageTransition` 0xA72A0, `ApplyStageTierSwitch` 0xA8510 (its type 2 branch calls `SetupFloorAndWalls`; the next tier comes from DOA3's table 0x21FC58 via 0xA8370) | **override 0xA8510** as Koku An's `nk_tier_switch`: next area from 5.1 (the faller's x, z on area 0), then `d2s_set_area` |
| Stair rule (areas 4 / 5) | DOA3 has no `IsStairTransition` found by name | host rule in the 0xA8510 override path, or a hand edit in 0xA72A0: the stair switch, the airborne fall (DOA3 `BeginAirborneStageFall` 0xA92C0) for a fighter > 1.0 above the new ground |
| Fall throws at 0x21 | DOA3 kind-0 fall throws (0xA96A0, table 0x2D3D68 / 0xA95D0 rows 0x2D3CD8): a 0xE wall within reach | as DOA3; DOA2U's 30 rows are not DOA3's 6. The tumble down a slope and its landing on 6 / 7 (`HandleStageFallThrowMoves`) **have no DOA3 twin**: host code reading `s_floor2u` |
| Other fighter's jump | 0xA6F80, `AimStageTransitionJump` 0xA2AF0, `PredictStageFallLanding` 0xA1F00 | as DOA3 (no anchors needed: DOA2U has none for Prairie) |
| Secondary group | DOA3's 0x37 / 0x40 / 0x43 / 0x4C | `d2s_secondary` for the new id |
| Over-the-wall falls (`StartWallSplatReactions` 0xA7990, `IsFullWallSplatType` 0xAB240) | not used: Prairie has no fall-over walls | check that the new id takes 0xAB240's default with types 8 / 10 / 0x14 / 0xE |
| Camera | 0x21DD0 / 0x244C0 | Koku An's `nk_fall_camera` with Prairie's shots |
| Reverb per area | `ApplyStageModeReverbRoom` 0x1046A0 | not needed (one room) |

### 5.7 Suggested build order

1. **Area 0 alone** (scale 1024, the start of every fight). Ground, walls (0x16 / 0x21 ->
   0xE), floors, the select row, sound, the scenery list, grass, props. Leave the
   transitions off: a fighter at the rim stays, as Yozakura's outside.
2. **Area 2 (north, scale 1024)** and the 0 -> 2 drop. This is the simplest
   transition: a plain fall with a shot (TransitionID 2) and DOA3's jump. It proves the
   6-area core, the 0xA8510 override and the direction picker.
3. **Area 3 (the bottom, scale 512 rebased to 1024)** and the 0 -> 3 drop (west). This
   adds the area 3 breakables, stones and the bone-ground particles.
4. **Area 4 -> 1** (south): this needs the per-area height scale (4 does not fit 1/1024),
   the stair rule and the tumble. Then 1 -> 3.
5. **Area 5** (2 -> 5 -> 3): the same slope machinery as 4.
6. The morph trees, the cutscene shots (left out) and online last.

## 6. Sound

| Record | Emitters | SE | Kind / trigger |
|---|---|---|---|
| 207 | 307, 308 | 0x400A, 0x4001 (attenuated) | two ambience loops |
| 208-210 | 309-311 | 0x4002-0x4004 | random one-shots (probably birds; not listened to) |
| 211 | 312 | 0x4000 | the area 0/1 prop impact (0x20E390) |
| 212 | 313 | 0x4005 | the area 3 prop break (0x215570) |
| 213-218 | 314-319 | 0x4006-0x4009, 0x400B, 0x400C | triggered one-shots (`Prairie_ProcessSoundTriggers` 0x2166E0; the fall bits of 0x210DE0) |
| 219 | 320 | 0x400D | the Bass throw 0x178 on floor 8 in area 4 |
| 220 | 321 | 0x400E | triggered |

* All emitters have view 0.
* The fall SE records 0xD5-0xDC (213-220) are chosen per area by 0x210DE0 through table
  0x77A588.
* **The shared core is too small:** `SE_RECS` 8 (needs 14), `SE_EMS` 12 (needs 15), and
  the bank (437,296 bytes) is over `SE_BANK_MAX` 0x36000 (DOA3's slot buffers 0x946320 /
  0x97C320). The bank-size fix is in the Ray House and Miyama docs.

## 7. Replays

DOA2U records the stage state per replay frame (`Prairie_SyncReplayState` 0x216420):
the break bits (+0x44), the prop-hit bits (+0x46) and the fall SE bits (+0x48 / +0x4A).
On a replay start or a seek it resets the pools listed in 4.2 #1.

* DOA3 re-runs the fight, so the falls, the throws and the area switches come back on
  their own **if the round starts in the same area**. The host must record the area at
  the round's start (and 0xE3A2DA) and restore it at the replay start. DOA3's replay
  hooks are 0x99F10 / 0x99D00 / 0x9A060 / 0x9A250. It must restore the live area at the
  replay's end.
* The area 3 breaks, the prop shakes and the SE triggers are driven by the re-run
  fight. The random parts (stones 1 in 12, debris, clods, birds) need a host RNG that is
  reseeded per replay, as Ray House's plan.

## 8. Notes for the shared core / other agents

* **D2S_AREAS is 2** (doa2u_stage.h); Prairie needs **6**. `d2s_after_floor` (d2s.c
  about line 901) takes the area from the tier byte A_TIER 0xC59863 with
  `t < D2S_AREAS`. DOA3 reads that byte as a two-tier flag (`ResetTierForRound` 0x76DD0,
  0xA8370's `* 0x14` row index, `IsTierPartnerLoaded` ...). **Keep A_TIER at 0 / 1**
  (0 = area 0, 1 = any lower area) and hold the real area (0-5) in a host variable that
  `d2s_after_floor` reads. Otherwise 0xA8370 indexes past DOA3's rows.
* **HeightScaleFactor** (3.3): `replay_ground` and `ground_y` assume 1024. Add a scale per
  area and a guest scale float with hand edits at 0xDBE20 / 0xDBFF0 / 0xDC0E0 (and
  0x82220 if it is a ground read). This is the first stage that needs it. Safari, Shrine
  and Great Wall may too: check their setups' HeightScaleFactor.
* **SE_RECS / SE_EMS / SE_BANK_MAX** (section 6).
* **`out_src[8]`** is exactly full for Prairie (6 grounds + apv + PVX). A stage with more
  sections needs it raised.
* **The prop table.** The guide's 0x6E3480 + id * 4 is wrong for this indexing. The
  base is **0x6E3360** (Prairie's slot 0x6E33DC; Koku An's row gives 0x750E38).
  RAYHOUSE_PORT.md's "0x6E3480[0x33] = 0" should be re-checked against 0x6E3360.
* **MIYAMA_PORT.md attributes 0x20D660 to Dragon Hill.** It is Prairie's chain update
  (`Prairie_ProcessChainObjects`, lists 0x77B3A8 by area).
* **`StageTransition_SelectByDirection` 0x210CF0** was already named (by another agent)
  and is Prairie-only (called only from `GetNextTransitionID`'s Prairie case). It was not
  renamed.
* **`IsStairTransition` 0x101D60**: stair stages are White Storm upper (1), Opera (1-2),
  Miyama (2), Dragon Hill upper (3, 5), Prairie (4, 5), Shrine / Safari (1), Great Wall
  (1, 3, 5, 7), Suspension Bridge (2) and the test stage. No DOA3 twin was found by
  name. Every stair stage's port needs the same host rule. Put it in the shared core
  (d2s), not prairie.c.
* **`HandleStageFallThrowMoves`'s slope tumble** (the fall move until floor 6 / 7, then
  the landing, then the switch when both fighters are on 6 / 7) is shared by every stage
  with 0x21 ledges and stair transitions. It also belongs in the shared core.
* **The shared bone-ground particle system** 0x26D7D0 / 0x26DD60 / 0x26E5B0 / 0x26EF50 /
  0x26F1D0 (Great Wall's `GreatWall_SpawnBoneGroundParticles` 0x1C96F7 also calls it) is
  unnamed. Port it once, in the shared core.
* **The anchor table 0x69EED8** (22 rows of 12 bytes {stage, TransitionID or -1, pad,
  entries, count}) also has rows for stages 57, 21, 30, 53, 0, 50, 52, 18, 27, 63-65, 10
  and 11.
* **The 0x64A560 shot table** has 169 rows of 20 bytes. A fighter field of -1 means any
  fighter.

## 9. Ghidra changes (DOA2.xbe)

70 Prairie-only functions were renamed (`Prairie_` + verb, as in the tables above; the
six ground setups are `Prairie_ApplyGroundArea0`-`5`). 14 plates end "doa3-recomp:
<plan>": Init, UpdateAndDraw, Lifecycle, the six ground setups, 0x210DE0, 0x216420,
0x214960, 0x20D660 and 0x216A60. Typed globals: `g_flPrairieFallAnchorsT4`
0x43E458 (float[32]), `g_flPrairieFallAnchorsT5` 0x43E4D8 (float[32]),
`g_dwPrairieFallSeRecords` 0x77A588 (dword[7]), `g_dwPrairiePropInterface` 0x77B680
(dword[4]), `g_abPrairiePrevArea` 0xE3A2DA (byte), `g_awPrairieFallSeBits` 0xE3AFA8
(word[2]). Shared functions (0x105380, 0x143B10, 0x10EBE0, 0x10BEC0, 0x101B10,
0x101D60, 0x1441B0, 0x144660, 0x14B010, 0x210CF0) were not renamed or re-plated.

## 10. Not touched

* Cutscenes (0x53 / 0x35 / 0x36) and their camera paths.
* Online (`Net_ShouldApplyStageState` paths in `Prairie_DrawPropsUpper`, and the online
  name table 0x9B9E0, not checked for 0x1F).
* The four grass functions 0x2121A0 / 0x2125F0 / 0x212A60 / 0x212CB0, the clod spawners
  0x213130 / 0x213550 / 0x213AE0, the dust trio 0x20F7E0 / 0x20F840 / 0x20F8F0 and
  0x20D990 were not split into update and draw roles, so they are unnamed.
* FUN_000622F0 (4.2 #7) is the fighters' shadow fade (on, frames, 0): off on areas 0 / 1, on elsewhere, over 3 frames.
* Which fighters ids 4 and 0x11 are in the shot table. 0x11 is Tengu (Miyama notes); the
  enum was not readable over HTTP.

## Offscreen buffers and bloom (2026-12-23)

The rule for every stage is STAGE_IMPORT_GUIDE.md section 29. On this stage:

* **Offscreen buffers** (Xbox size x Reflection resolution):
  * None.
* **Bloom**: none in DOA2U.
