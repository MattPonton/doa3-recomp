# White Storm (DOA2 Ultimate) as a DOA3 stage: research notes and port spec

Follows [STAGE_IMPORT_GUIDE.md](STAGE_IMPORT_GUIDE.md) and the shape of
[KOKUAN_PORT.md](KOKUAN_PORT.md) and [RAYHOUSE_PORT.md](RAYHOUSE_PORT.md). This is a
research-complete port spec. **Nothing is implemented yet.** The DOA2U functions and
tables named here are renamed and commented in the DOA2.xbe Ghidra project
(`WhiteStormUpper_*`, `WhiteStormLower_*`, `*WhiteStormUpper*`, `*WhiteStormLower*`,
`g_abWhiteStorm*`). The plate comments end with "doa3-recomp: <plan>". Shared functions
(0x105380, 0x143B10, 0x1441B0, ...) keep their plates; what this research found in them is
in section 9.

White Storm is two DOA2U stages that work as one fight:

* **Upper (id 0x00)** is the snowy mountain peak, with two areas (SubStageID):
  * area 0, the peak;
  * area 1, a snow slope (the ledge) about 4-6 below it.
* **Lower (id 0x03)** is the frozen lake at the bottom, with ice that reflects.

A fighter thrown or knocked off the peak lands on one of two places, depending on how they
left it:

* on the ledge (area 1 of the same stage);
* straight on the lake (a bank swap to the other stage).

From the ledge, a further fall reaches the lake. Weather is clear or stormy. The upper
tier has a breakable snowman. The lower tier has five breakable ice / rock props, snow
bursts and a mirror reflection on the ice.

## Status

**Core (rollback.487, STAGE_IMPORT_GUIDE.md 23): built, but multi-tier work is PAUSED (the user, 2026-12-08), and nothing below is tested in a fight.** Built: up to 9 areas, the real area held host-side (`d2s_area`) while the tier byte stays 0 / 1, the per-area height scale (`g_d2s_hscale` in 0xDBE20 / 0xDBFF0 / 0xDC0E0). DOA2U's 0x21 cliff edges can map to DOA3's 0xE stage-fall-throw edge in the AreaDef; the default is off while paused. Multi-area data goes in `D2STiers` through `d2s_tiers_set` (next area, fall damage, landing, scripted fall shots, jump anchors, fall edges, stairs, immediate switch). Ready too: the tier pair (`lower_id`), the lower's files from datadvd.afs, and the scale of 512.

| Step | Upper (0x00, GL1, 2 areas) | Lower (0x03, GL2, 1 area) | Where |
|---|---|---|---|
| 1 Files, T: names, a DOA3 id each (0x4E-0x5D), file rows | not started. datahdd.afs 162 / 163 | not started. **datadvd.afs** 208 / 209: the converter opens only datahdd.afs (shared core) | d2s.c, doa2u_stage.c |
| 2 Grounds, walls, floor (converter) | not started. **2 grounds.** Area 1 has height scale 512, which DOA3's fixed 1/1024 cannot hold (gen edits). Area 1 has no walls, and its wall count is stored through a register, a form replay_ground does not handle | not started. One ground, 103 walls | doa2u_stage.c, gen 0xDBE20 / 0xDBFF0 / 0xDC0E0 |
| 3 Stage Select row, art, flyby; reverb; lights, fog | not started. Singles row only (DOA2U row 8, not Tag). Flyby list 0x63FC20 (3 shots). Reverb room 26 / slow 100 | no row, no flyby (only by falling). Reverb room 29 / slow 103 | d2s.c |
| 4 Sound: env_GL.wva (shared by both tiers) + SE records / emitters | not started. **Bank 453,568 B > SE_BANK_MAX 0x36000** (shared core, as Ray House). Records 0-7, emitters 0-6 | not started. **Records 8-19 = 12 > SE_RECS 8**. Emitters 7-18 (12, fits) | d2s.c, doa2u_stage.c |
| 5 Stage code: effect inventory (section 5) | not started | not started | new whitestorm.c |
| 6 Props | snowman (1 prop, knocked over: 68 pieces) | 5 breakable props (debris, particles, SE) | whitestorm.c, D2SProps |
| 7 Transition (falls) | **not started: the first imported 2-stage tier pair.** TID 1 peak -> ledge (same stage, area switch as Koku An); TID 3 peak -> lake and TID 2 ledge -> lake (bank swap) | entered only by falling (or cutscene 0x1C) | whitestorm.c, recomp_manual.c (0xA8510, 0xA8370, 0xA68C0, 0xA1F00), tier-partner relocation |
| 8 Danger zones | 2 fall edges (area 0, while FALLING); the 0x21 cliff edge for DOA2U's fall throws; 0x16 open space; slip floor 6 | 1 move-dependent boundary set (0x440B78), slip floor 6 (ice) | whitestorm.c, d2s.c move_bounds_src |
| 9 Replays | not started (rule 10). Weather and snowman state | not started. Weather, 5 prop bits, the fall across the bank swap | whitestorm.c, d2s replay helpers |
| 10 Online | off | off | |

---

## 1. Identity

| | Upper | Lower |
|---|---|---|
| STAGE_ID | `STAGE_WHITE_STORM_UPPER` **0x00**, SubStageID 0 / 1 | `STAGE_WHITE_STORM_LOWER` **0x03**, SubStageID 0 |
| Files | `StageFileIDs` 700 / 701 -> GameFileList partition 1 = **datahdd.afs 162 / 163**: `stage_GL1.xpr` 6,201,344 B, `sGL1_dat.bin` 81,988 B | `StageFileIDs` 771 / 772 -> partition 0 = **datadvd.afs 208 / 209**: `stage_GL2.xpr` 5,363,712 B, `sGL2_dat.bin` 87,320 B |
| Companion | `CompanionStages` 0x695978[0] = 3: LoadStageAndCompanionStage 0xC90D0 loads the lower into the other slot | [3] = 0xFE (a lower tier) |
| Ambience bank | 0x693D90[0] = file 1374 = **env_GL.wva** (datahdd.afs 400), **453,568 B** | the same file (0x693D90[3]) |
| Reverb (0x6E3128 + id * 8) | room 26, slow motion 100 | room 29, slow motion 103 |
| SE row (0x7AD248 + id * 3) | {0, 0, 0}: records 0-7, emitters 0-6 | {0, 1, 1}: records 8-19, emitters 7-18 |
| Flyby (0x63FC90 + id * 8) | list 0x63FC20, 3 entries | none |
| Callbacks (`StageDrawFuncTables` 0x6E2F78 is an array of pointers) | [0] -> 0x6FE940: `WhiteStormUpper_Init` 0x1AA180, `_UpdateAndDraw` 0x1AA4E0, `_Lifecycle` 0x1AA380 | [3] -> 0x700580: `WhiteStormLower_Init` 0x1AF720, `_UpdateAndDraw` 0x1B0210, `_Lifecycle` 0x1AF950 |
| Props (0x6E3360 + id * 4; see the note below) | 0x7001A0 {count 0x136DC0 = 1, GetPropCollider 0x1A7AA0, IsDisabled 0x1A7B30, OnImpact 0x1A7B50}: the snowman at (0.59, 4.37), radius 0.575, height 1.5 (0x7003D8) | 0x700A30 {StageProps_Count5 0x1AB220, GetPropCollider 0x1ADD90, IsPropDisabled 0x1ADE10, OnPropImpact 0x1ADE20}: 5 props, `g_abWhiteStormLowerPropRows` 0x700A40 (0x1C a row) |
| Prop wall type (GetPropWallType 0x1024F0) | 0x22 (a splat type) | the default 0x13 |
| Footsteps (GetStageSurfaceType 0x14A4C0) | StageSurfaceSE_Always8: surface 8 (snow) everywhere. The body fall's second SE is 84, as on Koku An | ReturnZero: surface 0 |
| Code | 0x1A3E60-0x1AA6E0. It also holds the shared StageParticles 0x1A7B70-0x1A81E0 and cutscene-only `WhiteStorm_*` effects 0x1A5D00-0x1A7380 / 0x1A8820-0x1A89E0 | 0x1AADE0-0x1B0400, plus 0x1A4180 / 0x1A4190 / 0x1A7400 / 0x1AA3E0 in the upper's range. CutsceneDesert 0x1AA6F0-0x1AADA0 sits between the two |

Lower prop rows (0x700A40; x, z, radius, height):

| Prop | x | z | radius | height |
|---|---|---|---|---|
| 0 | 3.731 | -1.554 | 0.4 | 2.21 |
| 1 | -1.062 | 0.782 | 0.3 | 4.023 |
| 2 | 3.916 | 3.217 | 0.25 | 2.517 |
| 3 | 6.965 | 4.97 | 0.35 | 3.073 |
| 4 | 3.996 | 8.933 | 0.3 | 2.569 |

Notes:

* The guide names the prop interface table as 0x6E3480. **The table is 0x6E3360 + id * 4**,
  as ISLAND_PORT.md already says. For example, Yozakura 0x30 -> 0x6E3420 = 0x74EF7C.
* datadvd.afs entry 194 is another copy of `stage_GL1.xpr`.
* Stage 0x19 (CUTSCENE_DESERT) uses datadvd 230 / 231 (`stage_GL1Z` / `sGL1Z`). It is not
  needed for the fight.
* Both dats are under the 0x48000 preload limit.

### The dats

* GL1 (upper) top table: `[0x10, 0xDCD8, 0x124E0, 0]`.
  * Section 0 (0x10) is area 0's ground: {grid 0x18, wall vertices 0xD5C0, wall definitions
    0xD9F8, end 0xDCC8}.
  * Section 1 (0xDCD8) is area 1's ground: {0x18, 0x4808, 0x4808, 0x4808}, so no walls.
  * Section 2 (0x124E0) is a "PVX\0" "0100" block: count 0xA, offsets, "VPL" sub-blocks;
    7,012 B.
* GL2 (lower) top table: `[0x10, 0x11CC4, 0, 0]`.
  * Section 0 is the ground: {0x18, 0x114A8, 0x1197C, 0x11CB4}.
  * Section 1 is a PVX block (count 0xC), 14,420 B.
* **The PVX blocks are the occluder volumes.** Each object has a bounding sphere: the
  centre x, y, z at sub-block +0x10..+0x18 and the radius at +0x1C, reached through the
  offset at PVX + 0x14 + object * 4.
  * WhiteStormUpper_UpdateOcclusionFades 0x1A8590 reads them through dat +8 (section 2),
    for its 10 objects.
  * WhiteStormLower_UpdateOcclusionFades 0x1AC990 reads them through dat +4 (section 1),
    for its 12 objects.
  * Carry them through unchanged as LNK sections. The stage code reads them by DOA2U's
    section index, so keep that order.

LNK section pairs proposed (Koku An's layout: one top-level section per area ground, then
the stage's own sections):

| DOA3 stage | LNK section 0 | 1 | 2 |
|---|---|---|---|
| Upper | area 0 ground (from GL1 sec 0) | area 1 ground (GL1 sec 1) | GL1 sec 2 (PVX), as is |
| Lower | ground (GL2 sec 0) | GL2 sec 1 (PVX), as is | |

---

## 2. Reachability (which DOA2U modes and lists reach each tier)

| List | Upper (0x00) | Lower (0x03) |
|---|---|---|
| Stage Select rows 0x6E22A4 (0x18 B each) | **row 8** (name sprite 0x5003C, preview 0x5000D). Singles span 2 = {0, 21} only; **not Tag** (Tag span 1 = rows 16-20) | no row |
| Random singles 0x692BD0 | yes | no |
| Random Tag 0x692BC8 = {9, 0x37, 0x38, 0x33, 0x36} | no | no |
| Story random pool 0x692BA4 | yes. It is also **the fallback when the pool is empty** (RandomizeStageList 0xC4610) | no |
| Story fixed fights (StoryModeDefs 0x692658) | story 2 fight 1 (cutscene 0x43); story 5 fight 4 (cutscene 0x17, ending 0x49); story 11 fight 4 (cutscene 0x17, ending 0x18) | no |
| Random groups 0x693370 | none | none |
| GetStageIDToLoad 0xC7C80 (Survival = Danger Zone; Watch / Team / Battle Record use the pools) | through the pools above | no |
| Cutscenes | 0x17, 0x18, 0x1B, 0x43, 0x49 | **0x1C** (entered directly) |

**The lower tier is reached only by falling from the upper** (TID 2 or 3), or directly in
cutscene 0x1C. DOA3 should do the same:

* the upper gets a singles row, the singles random pool and the Story pool;
* the lower gets no row and no pool. It is the upper's tier partner.

**Direct entry to the lower tier** (StageTransitionPhase == 0, i.e. not by a fall):

* WhiteStormLower_Init 0x1AF720 rolls `WhiteStormLower_Stormy = Random & 1` (50%; forced 0
  online). After a fall it copies the upper's weather instead (WhiteStormLower_GetStormyWeather
  0x1A4180).
* With TransitionID 0, PredictStageFallLanding's helper 0x106880 uses a circle of radius 8
  around (-7, 2) (0x6A8324 / 0x6A832C / 0x6A8334) as the boundary, with wall type 0xF.

**The upper's weather** (WhiteStormUpper_InitWeather 0x1A3EB0):

* Storm on a 25% roll (`Random & 3 == 0`), unless WhiteStorm_RequestedWeather is 0 / 1
  (set by 0x1A4190).
* Cutscenes 0x17 / 0x18 / 0x1B / 0x49 and Story stages 4 / 5 force the storm.
* Online forces clear weather.
* The weather is recorded in the replay at +0x44.

---

## 3. Grounds

DOA2U's `SetupFloorAndWalls` 0x143B10 picks the setup:

| Ground | Setup | Cell | **Height scale** | Ref y | x | z | Counts | Walls | Dat |
|---|---|---|---|---|---|---|---|---|---|
| Upper area 0 (peak) | FUN_0013EEF0 | 0.25 | 1024 | -1.719 | -20.5..19 | -16.5..26.25 | 0x9F x 0xAC | 90 | GL1 top entry 0 |
| Upper area 1 (ledge) | FUN_0013EFD0 | 0.25 | **512** | -5.725 | -15.75..7.25 | -2.25..22.25 | 0x5D x 99 | **0** | GL1 top entry 1 |
| Lower | FUN_0013F0B0 | 0.25 | 1024 | -0.102 | -18.75..25.25 | -21.25..28.5 | 0xB1 x 200 | 103 | GL2 top entry 0 |

Each setup also stores `DAT_00E0D64C = 0`, so SampleHeight's 0xE000 "hole" test is off.

### 3.1 Two converter problems

1. **Area 1's height scale is 512.**
   * DOA2U's SampleHeight 0x146E90 divides by `HeightScaleFactor`.
   * DOA3 multiplies by the constant 1/1024 at 0x2511BC. Its readers are FUN_000DBE20
     (0xDBFB6), FUN_000DBFF0 (0xDC0B2) and 12 reads in FUN_000DC0E0 (0xDC1EC-0xDC51D).
   * Area 1's raw heights are 0..3101, so the ground spans y -4.72..1.30, about 6.0.
   * At 1/1024 that needs 6,202 units, which is past the grid's 12 bits (0xFFF = 4.0).
     **The grid cannot be rescaled.**
   * The fix: rollback-tagged gen edits at those 14 reads, to read a host float
     (`d2s_height_mul`: 1/1024 by default, 1/512 while the upper's area 1 is the ground).
   * `doa2u_stage.c` must also keep `v[1]` (the scale) in `D2SGround` and use it in
     `ground_y`, which hard-codes `/ 1024.0f` today. ground_y measures the wall heights for
     the CUT types.
   * 0x82388 also reads 0x2511BC. It is not a ground function, so leave it alone.
2. **Area 1's wall count is written through a register.**
   * The code is `XOR ECX,ECX` / `MOV [0xE0D65C],ECX` (opcode 89 0D).
   * `replay_ground` accepts only `F3 0F 10/11 modrm 05` and `C7 05`, and fails when the
     wall count is missing (`!wf`).
   * Add the `33 C9` + `89 0D moffs` pair (a zeroed register stored), or a per-area "no
     walls" flag in `k_stage`.
   * The other two setups are fine: their counts are `C7 05`, their floats `movss`.

### 3.2 Floor values (a cell's top 4 bits)

| Ground | Values (cells) | Where | DOA2U meaning | DOA3 material |
|---|---|---|---|---|
| Upper area 0 | **6** (1,597), 15 (25,751) | 6 is the whole peak: x -6.75..5.25, z -5..8.25 | 6 = snow: **slippery** (0x104AE0 slips on 5 / 6 / 9). It also marks the "landing ground" for HandleStageFallThrowMoves (6 / 7) | **6** (snow, slips; 0xA9AD0) |
| Upper area 1 | 0 (974), **7** (3,949), 15 (4,284) | 7 is the snow slope, x -13.75..6, z -1.5..20.75. 0 is a strip down its middle (x about -7..-3, z 0.5..14.75) | 7 = the fall throws' landing ground (HandleStageFallThrowMoves). Not slippery | **not 7** (DOA3 7 is a damage floor). Map 7 -> 0 and keep DOA2U's 7 in `s_floor2u` for the fall-throw rule |
| Lower | **6** (3,771), 15 (31,629) | 6 is the whole ice, x -6.5..12.25, z -8.75..14.75 | 6 = ice: **slippery** | **6** |

* Value 15 is outside, which is DOA3 8 (bit 3).
* DOA3's snow stage 0x44 also slips on material 0 (IsFighterOnSlipFloor 0xA9AD0). That
  special case is tied to DOA3's id 0x44, so it does not apply here.
* Footsteps do not depend on the floor value:
  * upper: always surface 8;
  * lower: always surface 0.

### 3.3 Wall types

**Upper area 0 (90 walls):**

| Type | Count | Height over ground | What it is (coordinates) | DOA2U behaviour | DOA3 |
|---|---|---|---|---|---|
| 0x10 | 8 | -0.19..1.26 | the west rocks at x -6.9..-6.6, z 4.7..5.7, and (5.5..5.7, 7.0..7.8) | wall, no splat | 8 |
| 0x12 | 10 | -0.30..0.99 | the south-west rim (x -6.1..1.1, z -5.3..1.1) | splat, always full | 10 |
| 0x16 | 4 | 0.20..0.55 | the north-east **open edge**, (1.76, 8.66)-(5.68, 7.77) | open space: a knocked fighter passes through (splat state 3). Also the edge for the 0x6A8210 stage-fall throws (0x104310) | **0xE** (as Koku An's doors; DOA3's kind-0 stage-fall throws 0xA96A0 accept it) |
| 0x17 | 29 | 0.53..2.00 | rocks round the peak | splat, low under 1.2 | CUT (0x14 low / 10 full) |
| 0x1A | 10 | -0.14..-0.06 | the west rim, x -6.9..-4.1, z -2.2..4.7 | splat, always low (the bend over) | 0x14 |
| **0x21** | 4 | -0.06..0.55 | **the north cliff edge**, (-6.59, 5.74)-(-6.19, 5.83)-(-4.25, 6.09)-(0, 7.32)-(1.76, 8.66) | solid, no splat. **The edge of DOA2U's fall throws** (CheckStageFallThrow 0x10BEC0 needs wall type 0x21 within the row's reach) | see 7.4 |
| 0xFE | 25 | | outer bound | not a wall | 0xFE |

**Upper area 1:** no walls. It is all floor 7 / 0 surrounded by 15 (see 7.6).

**Lower (103 walls):**

| Type | Count | Height | DOA2U | DOA3 |
|---|---|---|---|---|
| 0x1F | 81 | 1.15..2.01 | splat, low under 1.2 (the Miyama rule does not apply) | CUT (0x14 / 10); almost all of it is full |
| 0xFE | 22 | | outer bound | 0xFE |

The lower is in DOA2U's CheckSecondaryFallOverStage 0x101C00 group (stage 3), which means
`d2s_secondary` for the lower's DOA3 id. Neither tier is in IsStageFallOverWallAllowed
0x101B80, nor in the 0x101B10 group.

---

## 4. Sound

* **Bank.**
  * env_GL.wva is 453,568 B, past `SE_BANK_MAX` 0x36000 (221,184).
  * Both tiers use it. Ray House needs the same change: bigger stage SE bank buffers,
    with the DOA3 buffers repointed at 0x2D3E90 / 0x2D3E94 and sized like DOA2U's 0x96040.
  * With a bank swap both tiers sit in the two stage slots at once. Either load the bank
    once and share it between the pair, or budget two copies.
* **SE tables** (d2s.c `se_tables_load`): row {enable, a, b} -> records 0x7AD138[a..],
  emitters 0x7AD1C0[b..].

  | | Records | Emitters |
  |---|---|---|
  | Upper | 0: ambience loop; 1: storm loop (alternating, opcodes 16 / 18 / 19); 2-7: one-shots | 0: 0x4000 (-50); 1: 0x4001 (-20, wind; volume from AttenuateEmitter1ByDistance(2.2)); 2, 3: 0x4008; 4: 0x4009; 5: 0x400B; 6: 0x400D |
  | Lower | 8: loop; 9-11: the break SEs; 12-14: opcode 20 (random); 16-19 | 7: 0x4000 (-90); 8-14: 0x4002-0x4007; 15-18: 0x400A / 0x400C / 0x400E / 0x400F at (-7.1, -29.84, -58.83) |

  **`SE_RECS` (8) must go to at least 12** for the lower. `SE_EMS` 12 fits both tiers.
* **Upper UpdateStageSounds 0x1A4270.**
  * On SubStageID 1 (the ledge), the fall-landing / voice emitters follow Zack / Tina /
    Jann Lee.
  * Its trigger bytes are in replay record +0x48 / +0x49.
  * Init stops SE 0x4001 and sets the wind attenuation.
* **Lower UpdateStageSounds 0x1ACC30.** It plays the loop and the random records.
* Every emitter is 0x40xx with view 0, which `se_tables_load` accepts.

---

## 5. Effect inventory

Rule 11.1: every engine function the stage calls, with its port.

### 5.1 Upper: WhiteStormUpper_UpdateAndDraw 0x1AA4E0 (in order)

| # | Effect | DOA2U | Port |
|---|---|---|---|
| 1 | Reset on +0x87 | InitSnowmanPieces | whitestorm.c, at each reset |
| 2 | Stage matrix = world + (0, 1, 0) | | as other stages |
| 3 | Weather, frame counter, saved lights; StormyWeather <-> replay +0x44 | UpdateWeatherAndLights 0x1A4060 | host statics + replay snapshot |
| 4 | Snowman state sync (net / replay +0x45..+0x47) | SyncSnowmanState 0x1A9F00 | replay snapshot (section 8) |
| 5 | Light sets 0 / 1 (clear / storm) from 0x6FF118, fighter sets 0x6FF278 / 0x6FF3D8; set 2 is a cutscene dim | SelectLightSet 0x1A5A70, ApplyLightSet 0x1A58C0 | d2s lights by weather |
| 6 | Storm fog phases | UpdateStormFog 0x1A5AD0 | d2s fog, animated |
| 7 | Clear the snow-spray pool on +0x87 | ClearSnowSprayPool | kokuan.c spray port, shared |
| 8 | Clear weather: lens-flare occlusion | 0x2775B0(0x6FED88) | the shared lens-flare port (MIYAMA / BIOLAB docs: 0x276910 / 0x2775B0 / 0x276D40 / 0x276EE0) |
| 9 | Occlusion fades, 10 objects (skipped in cutscene 0x8E) | UpdateOcclusionFades 0x1A8590 (PVX spheres) | whitestorm.c |
| 10 | 0x47 opaque objects (table 0x6FEB60) | | draw list |
| 11 | **Deformable snow** (footprints, bodies) | ProcessDeformGroundFrame 0x273CB0 | **d2s_deform.c** (its header already names White Storm upper) |
| 12 | 30 pairs and 3 triples of objects with fades | DrawStageObjects 0x1A5BE0 | draw list |
| 13 | Snow spray off feet / bodies | ProcessSnowSprayFrame 0x2718D0 | kokuan.c spray (make shared) |
| 14 | Breath; storm gusts (particle type 5 at 6 emitters 0x700330) | WhiteStormUpper_EmitBreathAndGusts 0x1AA050 | kokuan.c breath_* (shared) + gusts |
| 15 | Stage particles | StageParticles_Update | shared StageParticles port |
| 16 | 2 objects 0x6FEBF0 (flags 0x700) | | draw list |
| 17 | **Snowman**: hit, knocked over (68 pieces, chunks, puffs, an SE), draw | UpdateSnowman 0x1A9A90, KnockOverSnowman 0x1A97B0, DrawSnowman 0x1A77F0 | whitestorm.c. Structured like Koku An's snowman (kokuan.c): generalise |
| 18 | Objects 0xF6 / 0xF7 / 0xFC when clear, 0xF8 / 0xF9 when stormy | | draw list by weather |
| 19 | Snow-spray matrices | BuildSnowSprayMatrices | shared spray |
| 20 | **Storm snow**: 500 point-sprite flakes following the camera (0x1A52C0 / 0x1A51F0), respawn RespawnWhiteStormUpperSnowFlake 0x1A5320; replay variant 0x1A4CD0 | UpdateSnow 0x1A57E0 | host point sprites, as kokuan.c snow_* |
| 21 | Stage sounds | UpdateStageSounds 0x1A4270 | d2s SE |
| 22 | Cutscene 0x1B scripted effects | 0x1A5D00-0x1A7380 | cutscene-only: not ported |
| 23 | Extra effect 3: snow point sprites 0x1A54A0, snow-spray draw 0x26F720, StageParticles_Draw | DrawParticlePass 0x1AA480 | host particle pass |
| 24 | Extra effect 5: lens flare 0x276EE0 when clear; cutscene blur | DrawExtraEffect 0x1A8530 | lens-flare port |

**Init 0x1AA180:**

* InitWeather; SnowmanHitFighter = 2.
* InitSnowParticles 0x1A45C0.
* StartDeformGroundRound.
* CreateSnowSprayPool(0, 0x6FF108, 0x1A5880).
* Saves the lights; fog phases; lens-flare reset 0x276910.
* Stops SE 0x4001; AttenuateEmitter1ByDistance(2.2).
* InitSnowmanState 0x1A9720: outside Story, a 1/16 roll for the snowman's variant; state 0
  otherwise.
* When stormy, FUN_0014B3B0(14, 566, -84.5, ...).
* StageParticles_ResetPool(data, 0x7001C0); render flags on object 0xFC.

**Lifecycle 0x1AA380:**

* msg 1, OnLoad 0x1A8430:
  * the snow buffers from the slot's dat / heap;
  * the random table;
  * CreateDeformGround 0x272FB0 (config 0x6FEF48);
  * FUN_0026F850 (the spray buffers);
  * post-FX shaders 0x273F80;
  * flags on object 0x27.
* msg 2: release.
* msg 4: DAT_006FE9D0 = -1.

**Other upper rules:**

* Fighter shadows +0.15 (0x62920).
* Fighter-effect blend ONE (0x64170, both tiers).

### 5.2 Lower: WhiteStormLower_UpdateAndDraw 0x1B0210 (in order)

| # | Effect | DOA2U | Port |
|---|---|---|---|
| 1 | Frame counter | | |
| 2 | Reset on +0x87: ResetSnowBursts, prop break state | ResetWhiteStormLowerBreakState 0x1AF2A0 | each reset |
| 3 | Saved lights; when stormy, fog 0x700798 | | d2s lights / fog by weather |
| 4 | Prop-state sync (replay +0x45 bits 0-4; +0x44 the breaker / prop nibbles; a restore re-runs 0x1AF2A0) | SyncWhiteStormLowerPropStates 0x1AFAA0 | replay snapshot |
| 5 | Clear weather: lens-flare occlusion 0x2775B0(0x7007D8) | | lens-flare port |
| 6 | 0x12 objects 0x70058C (flags 0x700) | | draw list |
| 7 | Occlusion fades, 12 objects | UpdateOcclusionFades 0x1AC990 (PVX spheres) | whitestorm.c |
| 8 | Stage objects | DrawStageObjects 0x1AC650 | draw list |
| 9 | Cylinder occluder fades for the 5 props | ProcessCylinderOccluderFades(0x700AD0, 5, 1) | whitestorm.c |
| 10 | **Ice and its reflection**: objects 0x76, then the reflection (ComputeStageMirrorCamera, SetStageMirrorTarget, the fighters with ApplyFighterLighting, the mirror objects 0x1AF0D0, ApplyStageMirrorDrawStates(0.275), DrawEffectObject 0x76), then objects 0x77 and 0x95 additive at 0.5 | DrawWhiteStormLowerIce 0x1AF670, RenderWhiteStormLowerIceReflection 0x1AF520, DrawWhiteStormLowerMirrorObjects 0x1AF0D0 | **d2s_mirror.c** (the user's rule: DOA2U's method, Reflection resolution honoured) |
| 11 | Breath; stage particles | StageParticles_EmitFighterBreath, StageParticles_Update | shared |
| 12 | 16-frame fighter position history | RecordWhiteStormLowerFighterPositions 0x1AED00 | whitestorm.c |
| 13 | Glow objects | DrawGlowObjects 0x1AB2B0 | draw list |
| 14 | Storm snow vertices (stormy only); replay variant 0x1ABEC0 | UpdateSnowVerts 0x1AB9A0 | host |
| 15 | Objects 0xA9 / 0xAF / 0x5D / 0x5E when clear, 0xAA when stormy | | draw list by weather |
| 16 | Scrolling glow UVs | ScrollGlowObjectUVs | whitestorm.c |
| 17 | 0x12 objects 0x7005B0 | DrawObjectIfVisible | draw list |
| 18 | While StageTransitionPhase is set, object 0x7005D4 is skipped during Zack / Tina / Bass / Tengu fall throws | | with the fall port (7.4) |
| 19 | Ambient snow (300 when clear) and snow bursts (600); replay variant 0x1AD5D0 | ProcessWhiteStormLowerAmbientSnow 0x1AD0F0, HandleWhiteStormLowerReplayFlakes 0x1AD5D0 | host point sprites |
| 20 | The 5 props sorted by distance, with glow overlays | DrawWhiteStormLowerProps 0x1ADE50 | whitestorm.c |
| 21 | **Prop breaks** (section 6) | ProcessWhiteStormLowerPropBreaks 0x1B0020 | whitestorm.c |
| 22 | Debris draw | DrawWhiteStormLowerDebris 0x1AE990 | whitestorm.c |
| 23 | Stage sounds | UpdateStageSounds 0x1ACC30 | d2s SE |
| 24 | Extra effect 1: ApplySavedLights 0x1AAE30 | | |
| 25 | Extra effect 3: lights, scrolling glows (clear), point-sprite snow DrawWhiteStormLowerSnowSprites 0x1ADA70, break particles DrawWhiteStormLowerBreakParticles 0x1AEC30, storm snow RenderWhiteStormLowerBlizzardFlakes 0x1AEDB0, StageParticles_Draw | DrawWhiteStormLowerParticlePass 0x1AF9A0 | host particle pass |
| 26 | Extra effect 5: lens flare when clear | DrawExtraEffect 0x1AC930 | lens-flare port |
| 27 | Cutscene 0x1C scripted effects | | cutscene-only: not ported |

**Init 0x1AF720:**

* Weather (section 2); InitAmbientSnow 0x1AAE80.
* Lens-flare reset.
* SetupStageTiledTarget.
* Flags on object 0x95.
* FUN_0014A9C0(0x700AD0, 5).
* InitTwoStateObjects 0x1AB230; InitScrollingGlowObjects 0x1AC800 (7);
  ResetFighterPosHistory.
* ResetWhiteStormLowerBreakState 0x1AF2A0; InitSnowParticles 0x1AB580.
* StageParticles_ResetPool(0x7014C8); ResetAuxState; render flags.

**Lifecycle 0x1AF950:**

* msg 1, LoadWhiteStormLowerResources 0x1AF1F0: slot buffers, random table, vertex shader,
  SetupSlotBuffers 0x1AD030, particle pool, post-FX shaders.
* msg 2: release.
* msg 4: ClearStageTiles.

### 5.3 Can DOA3's own snow stage take DOA2U's data?

DOA3's snow stage is STAGE_SNOW 0x44 (draw 0x15ED40, setup 0x15EBE0).

**What it has:**

* **Falling snow.** 0x161D30 picks the updater:
  * 0x160740 normal;
  * 0x160A10 / 0x160DC0 variants;
  * 0x161160 / 0x1613D0 replay;
  * 0x161640 paused.

  It is a vertex-buffer system that respawns flakes around the camera target (0x5A26C4 /
  0x591F58 / 0x5964F4) once they fall below ground - 2, and it plays SE 0x4003.
* **Slipping** on materials 6 and 0 (0xA9AD0, stage 0x44 only).

**What it does not have:** no deformable ground and no snow spray. No DOA3 function was
found by name or by search.

**Verdict:**

* Under the "same mechanism" rule, only the **slip floor** carries over: DOA2U's 6 becomes
  DOA3 material 6 on both tiers.
* DOA3's falling snow is a different implementation with its own buffer format, and it
  is keyed to id 0x44. DOA2U's storm snow (500 flakes, point sprites, its respawn
  rules), the deformable ground and the snow spray stay on the shared host ports:
  * `d2s_deform.c`;
  * kokuan.c spray / breath / snow, to move into shared code.

---

## 6. Props and breaks

**Upper: the snowman.**

* Collider at (0.59, 4.37), radius 0.575, height 1.5.
* GetPropWallType gives 0x22, a splat.
* OnImpact 0x1A7B50 records the hitter (SnowmanHitFighter); UpdateSnowman 0x1A9A90 then
  knocks it over (KnockOverSnowman 0x1A97B0: 68 pieces, chunks, puffs, an SE).
* InitSnowmanState 0x1A9720 rolls 1/16 outside Story.
* Port it as Koku An's snowman, through D2SProps. The user's choice for Koku An (Lost
  World's prop reaction, `hit_react` bit 0) applies only if the user wants it here too.
  That is a design choice, not DOA2U data.

**Lower: 5 props** (rows above).

* OnPropImpact 0x1ADE20 sets 0xE2AA74 / 0xE2AA75 (breaker, prop).
* ProcessWhiteStormLowerPropBreaks 0x1B0020 calls BreakWhiteStormLowerProp 0x1AFCF0:
  * 8 debris pieces from 0x700D10 + prop * 0x100, each moved by MoveWhiteStormLowerDebris
    0x1AE0A0 (gravity, bounce; SE records 10 / 11 on the first bounce; snow bursts; it
    hits the other props);
  * 50 particles (SpawnWhiteStormLowerShard 0x1AF370);
  * SE record 9 at the prop.
* **The fall-in rule.** During the fall to the lower tier, Zack's fall throw with the
  victim under y 3.4 breaks prop 2. It only matters if DOA2U's fall throws are ported
  (7.4).
* A broken prop is disabled (IsPropDisabled 0x1ADE10), so it stops colliding.
* The props are whole again at each reset.

---

## 7. The transition (upper -> lower)

### 7.1 DOA2U's data

`TransitionDefinitions` 0x6A7E98: stage 0 has type 0, stage 3 has type 1. Both use
ExtraInfo **`g_abWhiteStormTransitionRows` 0x6A7AD8** (4 rows of 0x14: {x, y, z offset,
u16 rotation, u8 LoadsOtherStage, u8 TransitionType}):

| TID | Offset (x, y, z) | Rotation | LoadsOtherStage | Meaning |
|---|---|---|---|---|
| 0 | (0, 0, 0) | 0 | 1 | none (direct entry to the lower) |
| 1 | (0, 0, 0) | 0 | 0 | **peak -> ledge**: the same stage, SubStageID 1 |
| 2 | (-7, -23.5, 14) | 0 | 1 | **ledge -> lake** |
| 3 | (-2, -20.95, 13.5) | 0 | 1 | **peak -> lake** |

* **GetNextTransitionID** 0x1441B0 (its twin is 0x144840), for White Storm upper:
  * SubStageID != 0 -> **2**;
  * area 0, with x >= 0 and neither fighter in a stage-fall throw (FUN_0010BA60) -> **3**;
  * otherwise -> **1**.

  The lower keeps the current TID.
* SetupSubStage 0x144660: on the upper, SubStageID = TransitionID. TID 1 is the ledge
  (IsStairTransition 0x101D60 is true for upper / TID 1).
* The switch is 0x102DC0 (DOA3 ApplyStageTierSwitch 0xA8510). It does the following:
  * FUN_00145010 runs GetNextTransitionID, then SetupSubStage;
  * GetTransitionData 0x100E50;
  * if LoadsOtherStage, WaitUntilCompanionStagesLoaded 0xC91E0 and
    `CurrentStageSlot ^= 1`;
  * both fighters are moved by the offset and rotation.

  DOA3's 0xA8510 is the same code: `StageBankIndex ^= 1` when the row's bank-swap byte is
  set, with WaitForTierPartnerLoad 0x7D4F0.

### 7.2 How a fighter leaves the peak

| Way | Where | DOA2U rule | TID |
|---|---|---|---|
| Knocked or thrown through the open edge | the 0x16 walls, x 1.76..5.68, z ~8 | open space (splat state 3). DetectStageFall 0x107FD0 starts the fall once all nine probes are over floor > 14 | 3 (x >= 0) |
| 7 "stage-fall" throws (0x6A8210, AnotherMoveRequirementThing kind 0) | toward a 0x16 wall | 0x104310 | 3: FUN_0010BA60 counts only the 30 fall throws, and the 0x16 edge lies at x >= 0 |
| **30 fall throws** (`g_awStageFallThrowMoves` 0x4417F0..0x441B38; StartThrowWallChecks 0x10C9E0 -> CheckStageFallThrow 0x10BEC0) | a 0x21 wall within the row's reach, in the throw's direction (QueryClosestWallInRange type 2) | the thrower and the victim go to the fall move. Zack 0x153 / 0x159 on the upper set IsClosedStance | 1 (a fall throw forces it) |
| While FALLING in area 0 | 2 fall edges, `g_abWhiteStormUpperFallEdges` 0x440800: (-6.75, 8.7)-(-5.75, 3.8) and (4.5, 6.5)-(7.25, 10) | QueryBoundaryPolylines: wall type 0x19, the air velocity reflected at half speed. This keeps the faller off the corners | |

**Leaving the ledge (area 1).** It has no walls. A fighter knocked onto floor 15 falls
(DetectStageFall), giving TID 2.

**HandleStageFallThrowMoves 0x10EBE0** handles every frame of a 30-row fall throw. A row
is 28 B: {fighter, ?, throw, fall, landing, landing2, ..., f32 reach at +20}.

| Fighter | Throw moves |
|---|---|
| Zack | 0x153 / 0x159 |
| Tina | 0x168 / 0x16A |
| Jann Lee | 0x142 / 0x144 |
| Ein | 0x145 / 0x147 |
| Ayane | 0x16D / 0x16F |
| Kasumi | 0x15F / 0x161 |
| Hayabusa | 0x186 / 0x188 |
| Gen Fu | 0x13B / 0x13D |
| Helena | 0x174 / 0x176 |
| Bass | 0x161 / 0x163 |
| Leon | 0x165 / 0x167 |
| Lei Fang | 0x152 / 0x154 |
| Tengu | 0x141 / 0x143 |
| Bayman | 0x179 / 0x17B |
| Hitomi | 0x16C / 0x16E |

The handler runs these steps:

1. On the throw move, once StageInteractionEnabled is set, NextMove = the fall move.
2. On the fall move, it samples the ground ahead and behind at the reach and takes the
   lower side.
3. On **floor 6 or 7** (not in a high jump) it switches to the landing move, or to
   landing2 when FUN_00101E80 (stage = White Storm upper).
4. On the landing move with IsStairTransition (upper, TID 1), with both fighters on floor
   6 / 7, it calls 0x102DC0: the area switch to the ledge.
5. On landing2 (upper), once the faller is below the transition height or
   StageInteractionEnabled, it calls 0x102DC0 and sets StageTransitionPhase = 1.

This is why the ledge is floor 7: it is the fall throws' landing ground.

### 7.3 After the switch

* **Fall damage** (FUN_00101EC0, from GetDamageToApply): 20 (upper, i.e. TID 1); on the
  lower, **50 for TID 3** and 40 otherwise.
* **The jumper.** The other fighter jumps down: StartStageTransitionJump 0x1027B0, with an
  upper-specific case. Its move is FUN_001022D0: 0x34 on the lower (the default is 0x33).
* **Jump anchors** (GetStageTransitionAnchor 0x14B010):
  * upper (WhiteStormUpper_GetStageVectorParam 0x1A8400): (-2.4, 1, 5);
  * lower (GetWhiteStormLowerJumpAnchor 0x1AF180): TID 2 -> (0, 18.5, -1.75), TID 3 ->
    (5.75, 22, -6.4), otherwise none.
* **Landing target** (FUN_0014AF60, from FUN_000F55A0 in PredictStageFallLanding 0xF63F0):
  GetWhiteStormLowerLandingTarget 0x1AF120 gives TID 3 -> (5.75, 2, -1.5), otherwise
  (0.75, 2, 2), and returns 2. (Ghidra's decompile drops the early return; the
  disassembly shows it.)
* **InitStageFallTrajectory 0xF2EC0.** On the lower with TID 1, the faller is placed 3.0
  from the other fighter, with velocity y -0.3.
* **LoadCommonPose 0xE4030.** On the lower, after a fall throw, pose heights are fitted to
  the ground.
* **Stage-fall table 0x69EED8** (12-byte rows {stage, TID, ptr, count}): row 10 = {0, 1,
  0x43E698, 2}. 0xF2AF0(0, TID 1) is true.
* **Camera.** ProcessScriptedStageCamera 0x32A90 uses table 0x64A560 (20-byte rows
  {script, keyframes, stage, TID, fighter}):

  | Stage / TID | Fighter | Shots (0x5C keyframes) |
  |---|---|---|
  | 3 / 3 | Hayabusa (4) and Tengu (0x11) only | 0x64A080: look-at src 6 (the middle), from src 3 (landing) + (-5.022, 2.434, 4.901), fov 50.07, end condition 5 / 3.917 |
  | 0 / 1 | any | 0x6473E8 (look-at the faller's hip, fixed point (-1.746, -1.663, 13.708), fov 45.129); 0x647448 ((0.26, 2.965, 6.451) moving (0, -0.02, 0.03), fov 45.329 -0.15) |
  | 3 / 2 | any | 0x6474A8 (look-at the other fighter's hip, offset (0, -2.441, 0), from (8.972, 1.748, 3.973), fov 45.769 -0.161); 0x647508 (look-at the faller + (0, 0.3, 0), from (5.42, 10.501, 1.676) moving (0, -0.05, 0), fov 45.668) |
  | 3 / 3 | any | 0x647568 (look-at the other fighter + (0, -1.144, 0), from the landing + (-5.022, 2.434, 4.901), fov 50.07 -0.13); 0x6475C8 (orbit, angles 71.478 / 153.334 / 3.101, fov 28.371 +0.1) |

  * Most shots end on [0, 1] / 3.917.
  * ProcessStageTransitionCamera 0x33780 sets wStageTransMode = 4 or 10 on the lower.
  * The fall-throw cameras on the lower come from SelectCameraStateForBattlePhase through
    0x2F120 / 0x2F2E0: Zack 0x6D, Tina 0x6F, Jann Lee 0x70, Leon 0x72, Bass 0x73,
    Tengu 0x74. Cutscene 0x8E uses 0x1D0 / 0x1D1.
* **Round carry-over.**
  * The lower's Init with StageTransitionPhase != 0 copies the upper's weather (0x1A4180).
  * Round-start resets go through the stage's Init. In DOA3, ResetTierForRound 0x76DD0
    decides which tier a new round starts on, as it does for Koku An.
  * **Open question:** a later round that starts on the lower runs the lower's Init with
    StageTransitionPhase 0, which re-rolls the weather (50%). Confirm on hardware or in
    DOA2U whether the weather changes between rounds after a fall.
* **The fall in the replay.**
  * DOA2U records stage bytes +0x44..+0x49 per frame.
  * DOA3 records StageBankIndex (+0) and the tier bytes 0xC59862 / 0xC59863 (+1 / +2).
    ReplayApplyStageState 0x9A250 restores them and re-runs SetupFloorAndWalls on a
    change.

### 7.4 Mapping to DOA3

**Ids and slots.**

* The upper and the lower each get a DOA3 id in 0x4E-0x5D, the file-row range, so that
  no file-table relocation is needed.
* The lower's dat must come from datadvd.afs, so `doa2u_stage.c` needs a per-stage
  archive: `find_entries` / `read_entry` open datahdd.afs only.
* **The tier-partner table must be relocated** (STAGE_SELECTION_AND_REPLAY.md 6.2;
  `g_abStageTierPartner` 0x2FF818 is 0x4E bytes). Then pair upper -> lower and mark the
  lower 0xFE.
  * AssignStageToSlots 0x7CBA0 then queues the lower into the other slot, as it does for
    DOA3's own pairs, and WaitForTierPartnerLoad 0x7D4F0 works.
  * This is the first imported stage that uses the two-slot pair (6.3).

**The tier switch.** The switch at 0xA8510 should go through DOA3's machinery, overridden
the way Koku An's is (`nk_tier_switch`):

* **TID 1 (peak -> ledge).** A same-stage area switch: `d2s_set_area(upper, 1)`, offset
  0, no bank swap. This is exactly Koku An's case.
* **TID 2 / 3 (-> lake).** A bank swap. Use DOA3's own code with a row built from
  `g_abWhiteStormTransitionRows`:
  * DOA3's offset rows have the same layout: {x, y, z, u16 angle +0xC, u8 bank swap +0xE,
    u8 return type +0xF, u8 computed +0x10}. For example, 0x3F / 0x43 share 0x21FA10 =
    (39.827, -17, 3.24), angle 0xAAA, bank swap 1.
  * So copy the 4 DOA2U rows into a host-filled guest block, with bank swap = LoadsOtherStage.
  * Either relocate / extend the 12-byte tier table 0x21FC58 ({stage, type, ptr}) with a
    row for the upper's id, or have the override look the row up and run the bank-swap
    path itself: the offset, WaitForTierPartnerLoad, `StageBankIndex ^= 1`, and the tier
    byte = TID.
* **The next-TID rule.** DOA3's 0xA8370 (DOA2U GetNextTransitionID) needs White Storm's
  rule:
  * area 1 -> 2;
  * area 0 with x >= 0 and no fall throw -> 3;
  * otherwise -> 1.
* **Which tier a fall goes to is decided by DOA3's DetectStageFall 0xA77B0** (the skeleton
  probes over the danger floor), as on Koku An. Hook only the switch.

**Falls through the open edge.** DOA2U's 0x16 becomes DOA3 0xE, open space, as on
Koku An. DOA3's kind-0 stage-fall throws (CheckStageFallThrowRequirement 0xA96A0, the
MoveRequirement rows 0x2D3CD8 / 0x2D3D68) already accept 0xE. This is the counterpart of
DOA2U's 0x104310 at 0x16.

**DOA2U's 30 fall throws at the 0x21 edge have no DOA3 counterpart.**

* DOA3's ProcessStageTransition 0xA72A0 calls only DetectStageFall and
  StartWallSplatReactions. It has no HandleStageFallThrowMoves.
* The rows name DOA2U move ids and motions (fall, landing, landing2), which DOA3's
  characters do not have.
* Following the "DOA3's equivalent" rule, the proposal is:
  * map 0x21 to **8** (solid, no splat), which matches DOA2U for hits;
  * keep a host list of the dat's 0x21 segments;
  * hand-edit 0xA96A0's kind-0 wall test (as Koku An's `nk_stage_fall_throw_off` edit at
    0xA96F8) so that on the upper's area 0 a hit on a 0x21 segment counts as 0xE. DOA3's
    own stage-fall throws then drop the victim off the cliff.
* The faller should land on the ledge (TID 1), because in DOA2U a fall throw forces TID 1
  (FUN_0010BA60 checks only the 30 fall-throw rows). The next-TID rule must therefore
  tell "a kind-0 throw that met a 0x21 segment" (-> 1) from one that met the 0xE open
  edge (-> 3 by x, as DOA2U's 0x104310 throws). The host can record this in the 0xA96A0
  edit. DOA3's state 0x9B26BC / 0x9B26B8 alone does not show it.
* **This is a design decision for the user**, because DOA3's throw set differs from
  DOA2U's 15 characters' cliff throws. The floor-7 landing rule and landing2 are then
  unused.

**Fall edges while FALLING.** Port the 2 polylines of 0x440800 as Koku An's `fall_edges`:
the push-out plus the half-speed reflection of DOA3's air velocity 0x5CE7D8 / 0x5CE764
while IsFighterOnAirTrajectory 0xA28C0. Generalise kokuan.c's code to polylines.

**Jump and landing.**

* Anchors: use the `nk_jump_anchor` pattern (0x9B26C4, 0x9B2832) with the values in 7.3.
  * The upper's anchor (-2.4, 1, 5) is for TID 1.
  * The lower's anchors are for TID 2 / 3. They are in lower-stage coordinates and apply
    after the bank swap.
* The landing target has no hook in DOA3 0xA1F00. Add a host hook for the lower id: TID 3
  -> (5.75, 2, -1.5), otherwise (0.75, 2, 2).

**Fall damage.** DOA3 GetFallDamageForPlayer 0xA68C0 defaults to 20. Hand-edit the
default case for the lower id: 50 for TID 3, 40 for TID 2. The ledge (TID 1) keeps the
default 20.

**Camera.**

* Generalise kokuan.c `nk_fall_camera` into shared code. It reads 0x64A560 rows by
  (DOA2U stage, TID).
* It needs to take the fighter column: the Hayabusa / Tengu row for 3 / 3. Tengu is not
  in DOA3, so map DOA2U's fighter id to DOA3's character.
* It also needs to handle rows whose shots start after the bank swap (stage 3 rows are
  played in the lower's coordinates).
* Koku An's camera matches only rows with e[4] < 0 (any fighter). White Storm needs e[4]
  matching too.

**The lower's move-dependent boundary.**

* 0x105380's lower case: when GetBoundaryMoveRequirementMatch 0x10B960 matches (any
  level), the 1 polyline set **`g_abWhiteStormLowerMoveBounds` 0x440B78** (7 points from
  (7.28, 13.84) to (0.63, 8.43)) gives type 0x11, and both fighters NoMove.
* Following the rule (0xAA8C0 is DOA3's own mechanism), add
  `case 0x03: *va = 0x440B78; *n = 1;` to d2s.c `move_bounds_src` and route the lower id
  into 0xAA8C0's stage switch, as Koku An / Yozakura do (rollback.484).
* The upper has no move-dependent set.

### 7.5 Interaction rules (DOA2U groups that name White Storm)

| DOA2U | Tier | DOA3 counterpart | Port |
|---|---|---|---|
| CheckSecondaryFallOverStage 0x101C00 | lower (3) | 0xABA50 group | `d2s_secondary` for the lower id |
| 0x101C70 (fires 0x14A380, a wall-splat event, to WhiteStormLower_SetStageEventParam 0x1AC920) | lower | none | whitestorm.c, from DOA3's splat state |
| IsStageFallOverWallAllowed 0x101B80, the 0x101B10 group | neither | | nothing |
| 0x63C70 (Tengu flags) | lower | n/a (no Tengu in DOA3) | nothing |
| 0x62920 shadow +0.15 | upper | | host |
| 0x64170 fighter-effect blend ONE | both | | host |
| 0x2F120 / 0x2F2E0 fall-throw cameras | lower | | only with DOA2U fall throws |
| CheckStageFallThrow 0x10BEC0 (Zack's closed stance) | upper | | only with DOA2U fall throws |

### 7.6 The ledge's outline

Area 1 has no walls, so in DOA2U a fighter past its floor simply falls (TID 2). DOA3 has
no such case:

* it tests every bone against the floor (ProcessFighterWallContacts 0x93210);
* a bone over a value >= 8 counts as a hit on the nearest wall (QueryNearestWallForBoundary
  0xDC7D0);
* with no wall, the result is undefined.

Proposal: the converter emits, for area 1 only, walls of DOA3 type **0xE** (open space)
along the boundary between floor 7 / 0 and 15. DOA3's pass-through then lets the fighter
over, and DetectStageFall starts the fall. Test it before settling; a ledge fall that
never starts is the risk.

---

## 8. Replays (rule 10)

DOA3 replays record per frame; stage statics are not rewound (STAGE_SELECTION_AND_REPLAY.md
5). For each tier:

| State | DOA2U record | DOA3 port |
|---|---|---|
| Weather (both tiers) | +0x44 | per fight; snapshot it at the fight's start |
| Snowman (upper) | +0x45..+0x47 (SyncSnowmanState 0x1A9F00) | per-frame host snapshot (`d2s_replay` helper, 5.4) |
| Upper sound triggers on the ledge | +0x48 / +0x49 | per-frame snapshot, or replay SEs through RecordReplayFighterSoundEffect |
| Lower props (5 bits) and breaker | +0x45 bits 0-4, +0x44 nibbles (SyncWhiteStormLowerPropStates 0x1AFAA0) | per-frame host snapshot. On a backwards seek, re-run ResetWhiteStormLowerBreakState and re-break from the bits |
| The fall (bank swap, area) | slot ^ 1 | DOA3 restores StageBankIndex and the tier bytes, and re-runs SetupFloorAndWalls. **`d2s_after_floor` then resets the whole stage module** (5.2): it must tell a replay seek from a real tier switch, or the snowman / props / snow reset mid-replay |
| Snow (both) | the replay variants 0x1A4CD0, 0x1ABEC0, 0x1AD5D0 | not needed: run the normal update on the replayed frames |

---

## 9. Notes for the shared core and other agents

1. **SE bank > 0x36000** (453,568 B). This is the same change as Ray House: bigger stage
   SE bank buffers.
2. **`SE_RECS` >= 12** (the lower's records 8-19).
3. **datadvd.afs support** in `doa2u_stage.c` (`find_entries` / `read_entry`, via the
   GameFileList partition). White Storm lower is on the DVD partition, and probably other
   stages are too.
4. **Height scale.**
   * `D2SGround` needs the scale (field 1), and `ground_y` must use it.
   * DOA3's 1/1024 constant 0x2511BC is read 14 times in 0xDBE20 / 0xDBFF0 / 0xDC0E0. It
     must become a host value for grounds with scale 512 (White Storm upper area 1).
   * Other DOA2U stages may use 512 too; check each setup's field 1.
5. **`replay_ground` form**: `XOR r32,r32` + `MOV [moffs32], r32` (89 /r, modrm 05) for a
   zero wall count. Ray House already needs `0F 57 C0`, `B8+r imm32` and `A3 moffs32`.
6. **Tier pairs.** This is the first imported upper / lower pair. It needs:
   * the tier-partner relocation;
   * a guest-built tier row for the imported upper's id (DOA2U's ExtraInfo rows copied as
     DOA3's offset rows);
   * the 0xA8510 override extended from Koku An's same-stage case to bank swaps;
   * a White Storm rule in 0xA8370.

   The same pieces serve Aerial Gardens, Crimson and Dragon Hill.
7. **Shared host code to lift out of kokuan.c:**
   * spray_* / breath_* / snow_*;
   * `nk_fall_camera`, which must match per fighter and handle other stages' rows;
   * `fall_edges`, which must take polylines (QueryBoundaryPolylines 0x105080) as well as
     Koku An's shapes (0x101620);
   * `nk_jump_anchor`;
   * the snowman.
8. **`move_bounds_src`**: `case 0x03` -> 0x440B78, 1 set.
9. **Guide corrections.**
   * The prop interface table is 0x6E3360 + id * 4, not 0x6E3480 (as ISLAND_PORT.md
     says).
   * DOA2U floor value 7 must never map to DOA3 7, which is a damage floor.
   * DOA2U 0x16 = DOA3 0xE, which also opens DOA3's kind-0 stage-fall throws.
10. **Findings in shared functions** (their plates are not changed):
    * **QueryStageBoundaryAndDangerWalls 0x105380.**
      * The upper has fall edges only in area 0 while FALLING: 0x440800, 2 sets.
      * The lower has move-dependent boundaries: 0x440B78, 1 set, any match level, type
        0x11.
    * **SetupFloorAndWalls 0x143B10.** Upper area 1 (FUN_0013EFD0) has height scale 512
      and 0 walls, the count stored through ECX.
    * **GetNextTransitionID 0x1441B0 / 0x144840**: the rule in 7.1.
    * **SampleHeight 0x146E90** divides by the ground's HeightScaleFactor (+4).
    * **0x101EC0 is the stage's fall damage**: White Storm lower 50 for TID 3, else 40.
    * **0x1022D0 is the jump-down move id**: 0x34 for the lower among others, default
      0x33.
    * **CheckStageFallThrow 0x10BEC0** fires only on wall type 0x21, which in DOA2U's
      data exists only on White Storm upper.
    * **AnotherMoveRequirementThing 0x104310** (kind 0) fires on 0x16 or on a fall-over
      type.
    * **DOA3 has no counterpart of HandleStageFallThrowMoves 0x10EBE0.**

---

## 10. Risks and open questions

* The ledge's outline in DOA3 (7.6). This is the largest unknown.
* The 30 DOA2U fall throws: DOA3's own throws replace them (7.4). This needs the user's
  agreement.
* Two copies of a 453 KB bank in a tier pair. Share one copy, or budget two.
* Whether the weather re-rolls on the lower between rounds (7.3).
* PVX: the reading in section 1 comes from the occlusion-fade code. No other reader was
  found.
* The upper's flyby (0x63FC20, 3 shots) was not decoded. Light / fog rows (0x6C9BF8 /
  0x6C9318 / 0x6CF4B8 / 0x6D4D78 + id * stride) go through the existing d2s tables, by
  weather. The spray config 0x6FF108 and the deform config 0x6FEF48 are read by the
  shared ports.

---

## 11. Ghidra changes (DOA2.xbe)

Functions renamed, each with a plate ending in "doa3-recomp: <plan>":

| Address | New name |
|---|---|
| 0x1A5320 | RespawnWhiteStormUpperSnowFlake |
| 0x1AD0F0 | ProcessWhiteStormLowerAmbientSnow |
| 0x1AD5D0 | HandleWhiteStormLowerReplayFlakes |
| 0x1ADA70 | DrawWhiteStormLowerSnowSprites |
| 0x1ADE50 | DrawWhiteStormLowerProps |
| 0x1AE0A0 | MoveWhiteStormLowerDebris |
| 0x1AE990 | DrawWhiteStormLowerDebris |
| 0x1AEC30 | DrawWhiteStormLowerBreakParticles |
| 0x1AED00 | RecordWhiteStormLowerFighterPositions |
| 0x1AEDB0 | RenderWhiteStormLowerBlizzardFlakes |
| 0x1AF0D0 | DrawWhiteStormLowerMirrorObjects |
| 0x1AF120 | GetWhiteStormLowerLandingTarget |
| 0x1AF180 | GetWhiteStormLowerJumpAnchor |
| 0x1AF1F0 | LoadWhiteStormLowerResources |
| 0x1AF2A0 | ResetWhiteStormLowerBreakState |
| 0x1AF370 | SpawnWhiteStormLowerShard |
| 0x1AF520 | RenderWhiteStormLowerIceReflection |
| 0x1AF670 | DrawWhiteStormLowerIce |
| 0x1AF9A0 | DrawWhiteStormLowerParticlePass |
| 0x1AFAA0 | SyncWhiteStormLowerPropStates |
| 0x1AFCF0 | BreakWhiteStormLowerProp |
| 0x1B0020 | ProcessWhiteStormLowerPropBreaks |

Globals labelled, each with a plate:

| Address | Name | Type |
|---|---|---|
| 0x6A7AD8 | `g_abWhiteStormTransitionRows` | TransitionExtraInfo[4] |
| 0x440800 | `g_abWhiteStormUpperFallEdges` | byte[16] |
| 0x440B78 | `g_abWhiteStormLowerMoveBounds` | byte[8] |
| 0x700A40 | `g_abWhiteStormLowerPropRows` | byte[140] |

Not changed: the shared functions 0x105380, 0x143B10, 0x1441B0, 0x10EBE0, 0x10BEC0,
0x104310, 0x101EC0, 0x1022D0 and 0x14B010. Their findings are in section 9. The functions
already named `WhiteStormUpper_*` / `WhiteStormLower_*` / `WhiteStorm_*` by earlier
passes were kept.

## Offscreen buffers and bloom (2026-12-23)

The rule for every stage is STAGE_IMPORT_GUIDE.md section 29. On this stage:

* **Offscreen buffers** (Xbox size x Reflection resolution):
  * None ported. The ice's reflection must follow the rule through `d2s_mirror.c`.
* **Bloom**: in DOA2U only in cutscene 0x1B's scripted blur (0x1A7380): not ported.
