# Demon's Church (DOA2 Ultimate) as a DOA3 stage: research notes and port spec

Follows [STAGE_IMPORT_GUIDE.md](STAGE_IMPORT_GUIDE.md) and the shape of
[KOKUAN_PORT.md](KOKUAN_PORT.md) and [RAYHOUSE_PORT.md](RAYHOUSE_PORT.md). This is a
research-complete port spec; nothing is implemented yet. Every DOA2U function and table
named here is renamed and commented in the DOA2.xbe Ghidra project (`DemonsChurchUpper_*`,
`DemonsChurchLower_*`, `DemonsChurch_*`, `SetupGround_DemonsChurch*`,
`g_..DemonsChurch..`). The plate comments end with "doa3-recomp: <plan>". Shared DOA2U
functions (0x105380, 0x107B60, 0x108200, 0x143B10, ...) are not re-commented; what they
do for this stage is recorded here (section 10).

Demon's Church is two stages in DOA2U, each one area, each in its own stage slot:

* **the upper tier** (DOA2U 0x0C, files `SN`): a belfry about 7 x 9 behind a giant clock
  face, two bells overhead, a low front rail, 19 bell ropes, a real-time clock, birds and
  flyers outside;
* **the lower tier** (DOA2U 0x0D, files `SN2`): the church's nave below, a cross-shaped
  floor with 4 pews, 3 candelabras, 11 ropes, candles, light shafts and a polished floor.

A fighter knocked or thrown through the clock face (the upper's back wall, wall type
0x14) falls 30 m into the nave. The clock's pieces fall with them, rubble and dust come
down when they pass y 17, and the other fighter jumps down after them. This is DOA2U's
companion-stage mechanism (two slots, `CurrentStageSlot` flipped), which DOA3 kept as its
tier pairs (two stage slots, `StageBankIndex` flipped). The port is therefore **two DOA3
ids, one tier pair**, not one id with two areas as Koku An is.

## Status

**Core (rollback.487, STAGE_IMPORT_GUIDE.md 23): built, but multi-tier work is PAUSED (the user, 2026-12-08), and nothing below is tested in a fight.** Built: up to 9 areas, the real area held host-side (`d2s_area`) while the tier byte stays 0 / 1, the per-area height scale (`g_d2s_hscale` in 0xDBE20 / 0xDBFF0 / 0xDC0E0). DOA2U's 0x21 cliff edges can map to DOA3's 0xE stage-fall-throw edge in the AreaDef; the default is off while paused. Multi-area data goes in `D2STiers` through `d2s_tiers_set` (next area, fall damage, landing, scripted fall shots, jump anchors, fall edges, stairs, immediate switch). Ready too: the tier pair (`lower_id`), the lower's files (SN2) from datadvd.afs, circular move boundaries (`d2s_move_bounds_circles`), the immediate switch (`immediate_tids`), and the drop offsets through the copied ExtraInfo. Left: splat row 9, which 0xA7990 reaches only for DOA3 stage 0x3F; it needs a routing edit.

| Step | State | Where |
|---|---|---|
| 1 Files, T: names, **two** DOA3 ids in 0x4E-0x5D (one per tier), file rows, the tier pair | not started; **needs the tier-partner table relocated** (STAGE_SELECTION_AND_REPLAY.md 6.2) | d2s.c, doa2u_stage.c |
| 2 Ground, walls, floor (converter), one StageDef per tier | not started; standard instruction forms, no converter work beyond the maps below | doa2u_stage.c |
| 3 Stage Select row (upper only), art, flyby; reverb; lights, fog | not started | d2s.c |
| 4 Sound: env_SN.wva (16 waves, **555,160 bytes**) + footsteps; SE records 90-98 / 99-109, emitters 122-129 / 130-139 | not started; **needs bigger stage SE bank buffers and SE_RECS >= 11** (shared core) | d2s.c |
| 5 Stage code: the effect inventory (section 4) | not started; two modules (church_upper.c, church_lower.c) with shared tier state | new files |
| 6 Props: bell (upper, system B), 3 candelabras (lower, system B), 4 pews (lower, system A) | not started; **system B has no D2SProps twin** | d2s.c, church_*.c |
| 7 Wall breaks: none in the dat; the pews break (system A) and become pass-through (0x22) | not started | church_lower.c, gen 0xA7990 |
| 8 Danger zones: the clock wall's fall (over-the-wall, state 4), move boundaries (prop circles on both tiers, one polyline set on the lower) | not started; **circles are a new d2s_move_bounds shape** | d2s.c, recomp_manual.c, gen 0xA72A0 / 0xA8370 / 0xAA8C0 |
| 9 Replays | not started (rule 10; DOA2U syncs record +0x44..+0x48 on both tiers) | church_*.c, d2s replay ring |
| 10 Online | off (as the other imported stages) | |

## 1. Identity

| | Upper (0x0C) | Lower (0x0D) |
|---|---|---|
| STAGE_ID | `STAGE_ID_DEMONS_CHURCH_UPPER` 0x0C | `STAGE_ID_DEMONS_CHURCH_LOWER` 0x0D |
| Companion | `CompanionStages` 0x695978[0xC] = 0x0D | [0xD] = 0xFE (a lower tier) |
| Files | `StageFileIDs` 706 / 707 -> GameFileList 0xA80001 / 0xA90001 = datahdd.afs **168 / 169** | 773 / 774 -> 0xD20000 / 0xD30000 = datadvd.afs **210 / 211** |
| xpr | `stage_SN.xpr` 4,151,296 bytes | `stage_SN2.xpr` 6,078,464 bytes |
| dat | `sSN_dat.bin` 42,292 bytes, 3 sections | `sSN2_dat.bin` 136,924 bytes, 3 sections |
| Ambience bank | `GetVoiceBankFileId` mode 1 (0x693D90 + id * 2): file 1389 = `env_SN.wva` (datahdd.afs 415), 16 waves, 555,160 bytes | the same bank (the upper's slot loads it) |
| Callbacks | `StageDrawFuncTables[0xC]` -> 0x780668: `DemonsChurchUpper_Init` 0x22C4B0, `_UpdateAndDraw` 0x22C6D0, `_Lifecycle` 0x22C130 | [0xD] -> 0x781588: `DemonsChurchLower_Init` 0x236190, `_UpdateAndDraw` 0x236BE0, `_Lifecycle` 0x236B50 |
| Code | 0x229700-0x22CBEF | 0x22CBF0-0x23702A |
| Props | system A 0x6E3360[0xC] = 0; **system B** 0x6E3480[0xC] = 0x781488 (the bell) | **system A** 0x6E3360[0xD] = 0x781C68 (4 pews); **system B** 0x6E3480[0xD] = 0x781CE8 (3 candelabras) |
| Footsteps | `GetStageSurfaceType` 0x14A4C0: `StageProps_Count4` -> surface **4** everywhere | `ReturnZero` -> surface 0 |
| Stage event | 0x14A380 -> `DemonsChurchUpper_OnRailHit` 0x22AC30 | -> `DemonsChurchLower_OnRailHit` 0x2317E0 |
| Reverb | rooms **39 / 113** (0x6E3128 + id * 8: room, slow-motion room via 0x14A140) | **40 / 114**; during the fall 41 (falling) and 40 (landed), set by `DemonsChurchLower_UpdateSounds` |
| Stage SE row | 0x7AD248 + 0xC * 12 = {4, 6, 6}: records **90-98** (9), emitters **122-129** (8) | {4, 7, 7}: records **99-109** (11), emitters **130-139** (10) |
| Flyby | 0x63FC90 + 0xC * 8 -> list 0x63FC34, 1 script (id 56) | none (count 0: the default list); the lower is never selected |
| Start positions | 0x693230 entry 11 -> 0x693190: centre (0, 3.36), angle 0x8000, distance 2.0 | entry 12 -> 0x6931A0: centre (0, 0), 0x8000, 2.0 |
| Fall damage | | `FUN_00101EC0` (GetDamageToApply / ApplyDamageToFighters) returns **60** for 0xD (most stages 20-50) |
| Transition | TransitionDefinitions 0x6A7E98 entry 5 {0xC, type 0, extra `g_abDemonsChurchFallTransition` 0x6A7B28, drop 0} | entry 6 {0xD, type 1, the same extra, 0} |

`g_abDemonsChurchFallTransition` 0x6A7B28 (0x18 bytes, one row): position (0, -30, 17),
rotation 0, LoadsOtherStage 1, type 0, field 4 0. `ApplyStageTransition` 0x102DC0
subtracts it: **lower = upper - (0, -30, 17)**, so y + 30 and z - 17. The clock wall at
upper z 7.95 lands at lower z -9.05, which is the nave's south wall (lower wall 23).
`GetNextTransitionID` 0x1441B0 gives the upper the default (0) and keeps the lower's;
`SetupSubStage` 0x144660 gives SubStageID 0 on both.

### The dats

Both are three top-level sections (the offset table ends with 0). The port keeps all
three in the LNK output, in order (`out_src` {-1, 1, 2}).

| Section | Upper `sSN_dat.bin` | Lower `sSN2_dat.bin` |
|---|---|---|
| 0 | ground: grid at +0x18, wall vertices +0x7D10, wall definitions +0x8190, end +0x8490 | ground: +0x18, +0x1B320, +0x1B9BC, end +0x1BE24 |
| 1 | PVX occluders for the 8 occlusion fades (2,676 bytes; `DemonsChurchUpper_UpdateOcclusionFades` 0x22B300) | PVX occluders for the 19 wall fades (6,952 bytes; `DemonsChurchLower_UpdateWallFades` 0x2317F0) |
| 2 | morph data for the 5 flyers (5,664 bytes; relocated by `DemonsChurchUpper_SetupMorphData` 0x22A930: 0x602F0 / 0x5DA10) | 15,744 bytes, **not identified** (no reader found by section index in 0x22CBF0-0x23702A); keep it |

With the 1 MB dat region (rollback.485) both fit whole.

## 2. Stage Select

* DOA2U select row 10: ids 0C 0C 0C, name sprite 0x50045, preview sprite 0x50015. It is
  in the singles span only (not the Tag rows 16-20). Only the upper is a selectable stage.
* Random: the singles pool 0x692BD0 includes 0x0C; the Tag pool {9, 0x37, 0x38, 0x33,
  0x36} does not. The new upper id goes into the singles lists only, as DOA2U has it;
  the lower id goes into no list.
* Flyby (the select reel, STAGE_SELECTION_AND_REPLAY.md 4): the upper has one script
  (id 56). `DemonsChurchUpper_DrawSkyObjects` 0x229FF0 draws sky object 0x57 instead of
  0x54-0x56 while `IsStageSelectFlybyRunning` 0x35D70, and the occlusion fades go to 1
  during the flyby: the reel needs the host to know it is running (the same flag the
  other ports read).
* Lights, fog, fighter lights: d2s `tables_load` reads DOA2U's rows by DOA2U id
  (0x6C9BF8 / 0x6C9318 / 0x6CF4B8 / 0x6D4D78 + id * stride), one row per tier. Fog rows:
  upper type 3, colour (255, 154.5, 167.3), end 1150; lower type 3, colour (255, 105.2,
  97.9). The stage code overrides them (section 4).
* Start positions: DOA2U has its own entries for both tiers (above). The d2s core does
  not port DOA2U's start table (0x693230 has Yozakura's 0x30 too, entry 7). With DOA3's
  default the fighters start near the upper's front rail. **Check by hand**; if wrong,
  this is a shared-core item (a start-position hook by imported id).

## 3. Ground

`SetupFloorAndWalls` 0x143B10: case 0xC -> `SetupGround_DemonsChurchUpper` 0x13F190, case
0xD -> `SetupGround_DemonsChurchLower` 0x13F270. Both write `Ground::Data` from dat section
0 and point `Ground::OtherData` at the same grid; 0xE0D64C = 0. The setups use only the
`F3 0F 10/11 modrm 05` and `C7 05` forms that `replay_ground` already handles.

| | Upper | Lower |
|---|---|---|
| Grid | cell 0.25, ref y -0.206, x -15.25..15.5, z -12.75..19.25, 124 x 129 | cell 0.25, ref y -0.414, x -25.75..25.75, z -26.25..40.75, 207 x 269 |
| Floor values | 0 the belfry floor (875 cells: x -3.5..3.5, z -1..7.9); 15 outside (15,121) | 0 the nave (7,080 cells: a cross, x -13..13 by z -4..4, the altar wing x -4..4 to z 22, the south wing to z -9); 15 outside (48,603) |
| Damage / slip floors | none | none |
| Walls | 96 | 141 |

The grid is x-major (`ix * count_z + iz`), as `ground_y` reads it.

### Walls

Heights are the wall vertices' y minus the ground (guide 8.4), sampled along each wall.

| Tier | DOA2U type | Count | Where, height | Proposed DOA3 type |
|---|---|---|---|---|
| Upper | 0x12 | 64 | small posts and edges round the floor, 0.12-0.92 (DOA2U does not height-check 0x12) | 10 (full splat), as Koku An |
| Upper | **0x14** | 4 | **the clock wall** at z 7.95 (and 7.82), x -3.46..3.51, 5.5 tall: DOA2U's fall-over wall | **0x18**, the over-the-wall fall (as Koku An's panels; approval in 0xABAE0 / 0xABB40, section 8) |
| Upper | 0x17 | 10 | side rails x +-3.46..+-3.96, z 3..7, 0.85-0.92; walls 80 / 91 are 0.1 m connectors rising to 5.48 | CUT (0x14 below 1.2, 10 above) |
| Upper | 0x1F | 8 | front rails at z -1.16..-0.04 and x +-3.4 z 0.7..2.1, 0.89-0.90; walls 79 / 92 at x +-3.5, z 6.9..7.9 (flanking the clock), 5.5 | CUT; the host must still know these were 0x1F (the rail-hit sound, section 4) |
| Upper | 0xFE | 10 | outer bound | 0xFE |
| Lower | 0x12 | 120 | the nave's pillar and wing outlines (height ~0; 2.3 at the 0x1F ends) | 10 |
| Lower | 0x17 | 2 | wall 96: the altar step at z 21.99, x -3.97..4.28, **1.00-1.20**; wall 115: x 3.85, z 14.2..17.3, 1.19 | CUT; wall 96 touches 1.20 at its east end, so the cut must compare strictly (< 1.2) or it leaves a 0-length full piece |
| Lower | 0x1F | 4 | wall 23: south wall at z -9.05, 2.09; walls 97-99: west wall at x -13.74, 2.32 | 10 (all full height); the host keeps them as 0x1F for the hit sound |
| Lower | 0xFE | 15 | outer bound | 0xFE |

Floors: 15 -> 8 on both tiers (the danger floor that DOA3's DetectStageFall 0xA77B0 needs
past the clock wall; outside on the lower, as Yozakura's). 0 stays 0.

StageDef rows (one per tier, each one area): upper `{0x13F190, len, block 0, section 0,
sub 0, walls {0x12->10, 0x14->0x18, 0x17->CUT, 0x1F->CUT}, floors {15->8}}`; lower
`{0x13F270, ..., walls {0x12->10, 0x17->CUT, 0x1F->10}, floors {15->8}}`. Footstep
surfaces: upper {4}, lower {0}.

## 4. Effect inventory

### Upper (`DemonsChurchUpper_UpdateAndDraw` 0x22C6D0)

Per frame: bell sync 0x22B640, the clock read, matrix E3C5C0, lens-flare sources
0x2775B0(0x780730), occlusion fades 0x22B300, the draw lists, bells 0x22C160 / 0x229B10,
light sets 0x780EB8 / 0x780D58, spinning objects, ropes 0x22B990 / 0x22BC70 / 0x22A5A0,
the clock 0x22B770 / 0x229D40 / 0x229F00, UV scrolls of objects 0x170 / 0x174, the
morph flyers, the flocks, the rail-hit sound 0x22C000; `SetExtraEffectFunc` 0 stub,
1 0x22B230, 3 0x22B240, 5 0x22B260. Init 0x22C4B0: resets E3BA60-63, reads the real-time
clock, fades to 1, flocks, `StageSlot_InitDownsampleTarget` {4, 4, 0.3, 0.75}, clock,
bells, saves the lights (E3C418), resets the lens flares (0x276910(0)), ropes, flyers.
Lifecycle 0x22C130: msg 1 -> 0x22B2B0 (post-FX shaders, morph data, work areas at
`StageDataAddresses[slot][1] + 0x600000` / `[0] + 0x20000`), msg 2 releases the shaders.

| Effect | DOA2U | Port |
|---|---|---|
| Real-time clock: hour / minute / second hands follow the Xbox clock (DampAngle), 7 gears turn, SE record 0x5E (94) each minute | `DemonsChurchUpper_InitClock` 0x229C30, `_UpdateClock` 0x22B770, `_DrawClockFace` 0x229D40, `_DrawClockObjects` 0x229F00 (objects 0x3E-0x42), `DemonsChurch_GetClockHandAngle` 0x229BB0; time from `FUN_002B8EFF` (KeQuerySystemTime) into E3C188 / E3C190 | host clock (local time); the time goes in the **shared tier state** (the lower's falling hands read it) |
| Two bells: damped swing, rung by a throw into the bell (prop B) | `_ResetBells` 0x229AC0, `_UpdateBells` 0x22C160, `_RingBells` 0x22B5D0 (SE records 0x5F / 0x60), `_DrawBells` 0x229B10 | host; trigger from the system-B prop impact (section 5) |
| 19 bell ropes: rope physics, pushed by fighters in splat state 1 / 4 | `_JostleRopes` 0x22B990, `_MoveRopes` 0x22BC70, `_DrawRopes` 0x22A5A0 (curves through **0x2DC70**, callback 0x22A560 -> `_DrawRopeSegment` 0x22A350) | host; port 0x2DC70 (shared with the lower) |
| 5 morph flyers on figure-of-eight paths, wings by 3 morph weights | `_InitMorphActors` 0x22C310 (**PrepareMorphBlockRuntime 0x5DAA0** on dat section 2), `_SetupMorphData` 0x22A930, `_MoveMorphActors` 0x22BE20, `_DrawMorphActors` 0x22A9A0 | **risk (7.3)**: port DOA2U's morph runtime (0x5DA10 / 0x5DAA0 / 0x602F0) or bake the wing poses |
| 2 bird flocks on elliptical orbits | `_InitFlocks` 0x22AC50 (configs 0x7814B8), `_MoveFlocks` 0x22ADA0, `_DrawFlocks` 0x22AE40 (also the sky point E3C7A8 for the flares) | host |
| Spinning objects (8 angles 0x7808F8) | `_SpinObjects` 0x229760, `_DrawSpinningObjects` 0x229860 | host |
| UV-scrolled objects 0x170 / 0x174, additive 0x178 | `_DrawScrollObjects` 0x229A40 | host |
| 8 occlusion fades (PVX, dat section 1) | `_UpdateOcclusionFades` 0x22B300 (alpha 0x7806B4, +-0.1 a frame, 1 on a cut or in the flyby) | d2s_occluder_clear, as yozakura.c / kokuan.c |
| Draw lists | `_DrawObjectList` 0x22A0C0, `_DrawObjectListB` 0x22A1D0, `_DrawAdditiveList` 0x22A250 | host draw |
| Sky objects 0x54-0x56 (0x57 in the flyby) | `_DrawSkyObjects` 0x229FF0 (extra effects 1 and 3) | host late list |
| Stencil object: +0xF0 drawn with the fighters' stencil mask | `_DrawStencilObject` 0x229700 (SetFighterStencilMask) | host; check DOA3 keeps a fighter stencil bit (else draw plain) |
| Light sets for the scenery | 0x780EB8 / 0x780D58, `_RestoreLights` 0x22A2F0 | d2s lights |
| Glow: downsample target {4, 4, 0.3, 0.75}, `ApplyStageGlow(1)` | Init, `_ExtraEffect3` 0x22B240 | d3d8_post_glow.c (Yozakura's glow) |
| Lens flares | sources 0x2775B0(0x780730), draw `_ExtraEffect5` 0x22B260 -> 0x276EE0(0x780780, 0x780730, 1.0) when 0x273FE0 allows, reset 0x276910(0) | the shared lens-flare port (also White Storm, Great Wall, Island) |
| Rail-hit sound: SE record 0x61 (97), or 0x62 (98) if the bone is at y >= 5 | `_OnRailHit` 0x22AC30 (stage event) -> E3BA62 -> `_PlayWallHitSE` 0x22C000 | host trigger: DOA3's splat (Player +0x40 -> 1) on a wall that was DOA2U 0x1F |
| Replay / net sync | `_SyncBells` 0x22B640 (+0x44 low nibble, +0x45), `_PlayWallHitSE` (+0x46) | section 6 |

### Lower (`DemonsChurchLower_UpdateAndDraw` 0x236BE0)

Per frame, in order: the reset on stage work +0x87; matrix E3D910 = World * T(0, 1, 0);
pew sync 0x233930, candelabra sync 0x2332A0, fall lights 0x22CBF0; E42594 = the look-up
view (eye y > 10 or a transition running); light and fog saves; the fighter trail
0x235BA0, wall fades 0x2317F0, cylinder fades 0x22CDF0, the structure 0x22D690; landing
0x233DE0 / 0x233BE0; arrival debris 0x233B60 / 0x22E650; draws (columns, pews,
candelabras, ropes, candles, chips, dust, pew pieces, the reflected scene 0x233670,
objects 0x6A0-0x6B0); light set 0x7816C8; fog 0x781C48; late objects; UV scrolls of
0x4C0 / 0x4C4 (-0.0015) and 0x4C8 / 0x4CC (-0.001) with the look-up view;
`SetExtraEffectFunc` 0 stub, 1 0x2363E0, 3 0x236B80, 5 0x236BC0. Init 0x236190 (arrival
vs round start by `StageTransitionPhase`), Lifecycle 0x236B50 -> `_OnSlotLoaded` 0x236420
(work areas: chips 300 x 0x3C, big pew pieces 29 x 0x88, small 50 x 0x88, dust).

| Effect | DOA2U | Port |
|---|---|---|
| **Arrival debris**: on arrival from the upper, 38 groups of the clock's pieces fall with the faller (the hands at the real time), SE record 0x68 (104) on frame 1, rumble 0x2B6 on both pads | `_InitArrivalDebris` 0x22E5D0, `_ResetArrivalDebris` 0x22E4D0, `_RunArrivalDebrisTimeline` 0x233B60 (groups 0x7869A8, starters 0x786CC8: `_StartDebrisChunksA-D` 0x22EAF0 / 0x22EC50 / 0x22EDD0 / 0x22FC70, `_StartDebrisClockHands` 0x22F9C0, `_StartDebrisFlakes` 0x22FB10; movers 0x786C90), `_UpdateArrivalDebris` 0x22E650 (follows the faller until y < 10), `_DrawArrivalDebris` 0x22E730 | host; started by the tier switch (section 7), reads the clock from the shared tier state |
| **Landing**: when the faller passes y 17: 8 rubble groups fall from above, the floor shows broken (object 0x678), dust (150 motes, radius 4.5), rumble 0x889 on the faller, SE record 0x66 (102); stone chips on each rubble landing | `_UpdateLanding` 0x233DE0, `_StartLandingRubble` 0x230160, `_ArmRubbleGroup` 0x230210, `_InitRubblePieces` 0x230350, `_MoveLandingRubble` 0x233BE0 (gravity 0.00272), `_DrawLandingRubble` 0x22FEB0, `_InitLandingRubble` 0x22FDC0, `_ResetLandingRubble` 0x2300C0 | host |
| Dust (300 point sprites) and chips (300 objects) | `_SpawnDust` 0x230980, `_MoveDust` 0x234220, `_DrawDustPoints` 0x234420, `_CarveDustBuffers` 0x234170; `_SpawnChips` 0x230760, `_MoveChips` 0x233F40, `_DrawChips` 0x230680 | dust through d2s_points_*; chips as stage objects |
| **Pews** (system A props): break when splatted into: 29 big + 50 small pieces, SE 0x67 (103); a bounce shatters the big pieces (SE 0x69 / 0x6A); a broken pew turns pass-through (section 5) | `_OnPewImpact` 0x22CD40, `_UpdatePews` 0x2369E0, `_BreakPew` 0x2364A0, `_ShatterPewPieces` 0x234BC0, movers `_MoveBigPewPiece` 0x234EC0 / `_MovePewSeatPiece` 0x235400 / `_InitSmallPiece` 0x231200, `_DrawPews` 0x22E370, `_DrawPewPieces` 0x2313B0, `_ResetPewPieces` 0x231190, `_GetPewWallType` 0x231B30 | host, D2SProps (section 5) |
| **Candelabras** (system B props): knocked over by a throw into them, 4 big pieces + 16 candles, SE 0x6B (107), the body's landing SE 0x6C (108) | `_OnCandelabraImpact` 0x22CDD0, `_SyncCandelabras` 0x2332A0 -> `_KnockCandelabra` 0x231E50, movers 0x7821C0 (`_MoveCandelabraBody` 0x2326E0 -> `_BreakFallenCandelabra` 0x232290, `_MoveCandlePiece` 0x2329F0, `_MoveBouncingCandlePiece` 0x232DD0, `_ComputeImpactSpeed` 0x22D470), `_MoveCandelabraPieces` 0x22D4C0, `_DrawCandelabras` 0x22D040, `_DrawCandelabraPieces` 0x22D530, `_GetCandleMatrices` 0x22D3F0, `_InitCandelabras` 0x22CFB0 | host; needs the system-B trigger (section 5) |
| 11 ropes, pushed by splatted fighters, SE 0x65 (101) at the nearest | `_JostleRopes` 0x234770, `_SwayRopes` 0x234A10, `_DrawRopes` 0x230E30 (0x2DC70, callback 0x230DF0 -> `StageFx_DrawStretchedBetweenPoints` 0x230BE0) | host; 0x2DC70 |
| 12 wall candles (flicker, halos), 2 sconces | `_InitWallCandles` 0x22CF50, `_DrawWallCandles` 0x231B70 | host |
| 19 wall fades (PVX, dat section 1), 7 cylinder fades | `_UpdateWallFades` 0x2317F0, `_AnyFadeActive` 0x22E070, `_DrawFadeOccluders` 0x22E190; `_UpdateCylinderFades` 0x22CDF0 (`ProcessCylinderOccluderFades` 0x14B690 on 0x781D50, `_GetFadeCylinder` 0x22CF30) | d2s_occluder_clear; 0x14B690 as kokuan.c |
| Structure, columns, windows, altar, faded objects, late objects | `_DrawFadedStructure` 0x22D690, `_DrawColumns` 0x22DFB0, `_DrawWindows` 0x22E2C0, `_DrawAltar` 0x230AE0, `_DrawFadedObjects` 0x22DEE0, `_DrawLateObjects` 0x2335D0 | host draw |
| Light shafts (4, additive, by eye distance and angle 0x14A7B0, UV scroll) and window glows | `_DrawLightShafts` 0x235EA0, `_DrawWindowGlows` 0x2316E0 (extra effect 1, `_ExtraEffect1` 0x2363E0) | host late list |
| Polished floor: the reflected scene from **pre-mirrored meshes** (objects 0x390-0x3C8), not a render target | `_DrawReflectedScene` 0x233670 (light set 0x781988, fog 0x781C48) | draw as DOA2U does; not d2s_mirror |
| Glow: full-res target {4, 4, .., 0.6}; a separate glow scene (lamps, fog E3D960, light set E3CB68, object 0x688 at 0.85 while the eye is under 17) rendered into it and composited | `_ExtraEffect5` 0x236BC0 -> **0x2768A0**(`_DrawGlowScene` 0x2334B0, 1, 0), `_DrawGlowLamps` 0x22DA90 | d3d8_post_glow.c needs a "glow scene" mode (render a list into the glow target), not only Yozakura's downsample |
| Light sets 0-2 for scenery and pews | `DemonsChurch_ApplyLightSet` 0x22CCC0 (0x7816C8 / 0x781828 / 0x781988 / E3CB68), `DemonsChurch_RestoreLights` 0x22CC60 | d2s lights |
| Fighter lights while falling (the lower fighter at y >= 17) | `DemonsChurch_SetFallFighterLights` 0x22CBF0 (0x781AE8..0x781BF0) | GuestStage.fighter_lights |
| Fighter trail (16 positions) | `_InitFighterTrail` 0x231610, `_RecordFighterTrail` 0x235BA0 | host |
| Sounds: reset stops emitters 0x83-0x88, 0x8A; reverb 41 falling / 40 landed during a transition; the rail-hit SE 0x6D (109) | `_UpdateSounds` 0x235D00, `_OnRailHit` 0x2317E0 (E3D904) | d2s_area_room-like call by phase; host trigger as the upper's |
| Dead code | `_SpawnDustRing` 0x2304A0 (no references) | skip |
| Replay / net sync | `_SyncPews` 0x233930 (+0x44, +0x45), `_SyncCandelabras` 0x2332A0 (+0x46, +0x47), `_UpdateSounds` (+0x48), `_UpdateLanding` (a rewind above y 17 resets the rubble) | section 6 |

### Sound

* **Bank.** `env_SN.wva`: 16 waves 0x4000-0x400F, 555,160 bytes, far over `SE_BANK_MAX`
  0x36000 (221,184). The biggest is 0x4004 (137,376, the landing). Both tiers use the one
  bank. DOA3's own tier pairs give the bank to the upper id only (0x303B48: 0x34 -> 19,
  0x42 -> -1; 0x35 -> 20, 0x3C -> -1; 0x36 -> 21, 0x40 -> -1); do the same (upper: its
  own dmy.bin value, lower: -1). Splitting the bank per tier does not help: the lower's
  waves alone are 424,584 bytes. **Shared-core need: bigger stage SE bank buffers.**
* **Footsteps**: surface 4 on the upper, 0 on the lower: `build_se_bank` appends the
  game_se waves for {4, 0}.
* **Records and emitters.** All emitters are world space (view 0) and in the 0x4000 bank;
  all opcodes are ones the d2s interpreter has (0-12, 16, 18, 19, 22). Counts: 9 and 11
  records (> `SE_RECS` 8: **raise it to 11**), 8 and 10 emitters (<= `SE_EMS` 12).

| Record | Emitter, wave, position | Script | Trigger |
|---|---|---|---|
| 90 | | end only | |
| 91 | 122, 0x4000, (0.32, 1.22, 0.5), base -20 | stop, fade in 15, play | ambience loop (at reset) |
| 92 | 123, 0x4001, (8.09, 1.81, 4.06), min 4.2, rolloff 2.0 | stop, play | at reset (wind at the east arch) |
| 93 | 124, 0x4001, (-8.39, 1.69, 4.41) | wait 15, play | at reset (west arch) |
| 94 (0x5E) | 125, 0x4006, the clock (0.39, 1.23, 10.4) | halt, play, restart | each minute |
| 95 / 96 (0x5F / 0x60) | 126 / 127, 0x4009 / 0x400A, the bell (-0.1, 1.69, 2.65) | halt, play | `_RingBells` |
| 97 / 98 (0x61 / 0x62) | 128 / 129, 0x400D / 0x400F | halt, play | rail hit (bone y < 5 / >= 5), at the bone |
| 99 | | end only | |
| 100 | 130, 0x4000, base -65 | fade in 15, play if stopped | ambience loop |
| 101 (0x65) | 131, 0x4002 | halt, play | rope pushed |
| 102 (0x66) | 132, 0x4004 | If (3) volume 35 else 75; halt, play | landing |
| 103 (0x67) | 133, 0x4005, a pew | halt, play | pew break |
| 104 (0x68) | 134, 0x4003 | If (3) volume -24 else 14 | arrival debris, frame 1 |
| 105 / 106 (0x69 / 0x6A) | 135 / 136, 0x4007 / 0x4008 | halt, play | pew pieces shatter |
| 107 (0x6B) | 137, 0x400B | halt, play | candelabra knocked |
| 108 (0x6C) | 138, 0x400C | If (3) volume -30 else 10 | candelabra lands |
| 109 (0x6D) | 139, 0x400E, west wall (-13.74, 2.17, 1.96) | halt, play | lower wall (0x1F) hit, at the bone |

* The upper's bell reset (`_UpdateBells` 0x22C160) stops waves 0x4009 / 0x400A / 0x4003 /
  0x4004 and emitters 0x83 / 0x85 / 0x87-0x8A (the lower's): DOA2U silences the lower's
  sounds when a round starts on the upper. The lower's Init on arrival stops 0x4000 /
  0x4001 (the upper's ambience). The d2s SE state is per stage index: the two modules
  must hand the bank over at the switch (one `SeStage` for the pair, or a switch call).

## 5. Props and breakables

DOA2U has **two prop systems**, and Demon's Church is the only stage that uses both:

| | System A | System B |
|---|---|---|
| Table | `StagePropFuncTables` 0x6E3360 {count, collider, disabled, impact} | 0x6E3480, the same layout |
| Readers | `CallPropOnImpact` 0x14A260, `SweepProbeAgainstProp` 0x145AB0, `GetPropCollisionInfo` 0x146290, `GetPropWallType` 0x1024F0: props a fighter is splatted into | `CountCurrentStageProps` 0x14A290: the throw wall check (`StartThrowWallChecks` -> 0x106AA0 -> 0x145FD0: an elliptical prop within 2.0 in the throw's direction, +-0x1555, becomes the throw's wall, `g_aiFighterHitPropIndex`), the move boundaries (0x1016A0), `NotifyStagePropImpact` 0x14A350 on GroundSlamType 3 in 0x107B60 |
| Users | 0, 1, 3, 8, 0xD, 0xF, 0x13, 0x1F, 0x21, 0x30, 0x31, 0x34, 0x37, 0x39 | 0xA / 0xB (0x752864), **0xC, 0xD**, 0x47 |
| DOA3 | 0xE8DC0 / 0xE8E60 / 0xE8F60 / 0xE8FD0, d2s `D2SProps` | **no twin found** |

Note: the guide (section 8, "prop interface by stage at 0x6E3480 (Yozakura's 0x74EF7C)")
and the plate of 0x14A290 name the wrong table for Yozakura: 0x74EF7C is 0x6E3360[0x30]
(system A). D2SProps is system A.

### Upper: the bell (system B, 0x781488)

* {`ReturnTrue` 0x136DC0, `DemonsChurchUpper_GetBellCollider` 0x22ABA0, `ReturnZero`,
  `DemonsChurchUpper_OnBellImpact` 0x22AC00}: 1 prop, `g_flDemonsChurchBellCollider`
  0x781498 {x 0, y 4.0, z 2.65, -, rx 1.75, h 4, rz 1.75}, collider y 5.0.
* A throw toward the bell (the opponent within 2.0 + 1.75 of (0, 2.65), i.e. almost
  anywhere on the belfry floor) becomes a wall throw into it; its slam (GroundSlamType 3)
  rings the bells (E3BA61 += 1, E3BA60 = 2). It is also a move-boundary circle (section 8).

### Lower: 3 candelabras (system B, 0x781CE8) and 4 pews (system A, 0x781C68)

* Candelabras: {`StageProps_Count3` 0x22CD60 (shared with Koku An), `_GetCandelabraCollider`
  0x22CD70, `_IsCandelabraDown` 0x231B60 (flag 0x782052 + i * 20), `_OnCandelabraImpact`
  0x22CDD0 (E3D902 fighter, E3D903 prop)}. `g_flDemonsChurchCandelabraColliders`
  0x781CF8: x 0, z 20.25 / 15.75 / 11.25 (the altar wing's aisle), r 0.75, h 4. A throw
  into one knocks it over (it then stops being a prop and a boundary).
* Pews: {`StageProps_Count4` 0x1824C0, `_GetPewCollider` 0x231AB0, `ReturnZero`,
  `_OnPewImpact` 0x22CD40}. `g_flDemonsChurchPewColliders` 0x781C78: (+-3.75, +-3.75),
  r 0.65, h 4; r 1.25 once broken. A splat into a pew breaks it (`_UpdatePews` 0x2369E0).
* **A broken pew is pass-through.** `GetPropWallType` case 0xD (`_GetPewWallType`
  0x231B30): a whole pew is 0x13 (a normal prop wall); a broken pew is **0x22** once its
  pieces have shattered (`g_dwDemonsChurchPewPiecesWhole` E3CB60 = 0). On 0x22,
  `StartWallSplatReactions` 0x107550 gives splat row 9 and sets the fighter FALLING at
  ground height (the fighter crashes through the remains), as White Storm's prop. DOA3
  keeps DOA2U's rows 9 / 10 in `g_awWallSplatMoves` (guide 8.5); only row 10 is reachable
  today (Lost World's case). Port: a D2SProps per-prop "reaction" hook that can pick row 9
  for a broken pew (extend `hit_react` from a bit to a row), checked in the same
  0xA7990 call sites as `d2s_prop_reaction`.

### Port of system B

DOA3 has no throw-into-prop system that the host can fill: 0xE8DC0's family is system A.
Options, in order of preference:

1. Run DOA2U's rule in the host: hook DOA3's throw wall check (the twin of 0x106AA0,
   found through `CheckThrownTowardWall` 0xA9BD0 / 0xAD790) to test a host list of
   system-B ellipses for the current imported stage; on a hit set DOA3's thrown-to-wall
   state toward the prop and, at the throw's slam (DOA3's own slam state, since DOA2U's
   GroundSlamType 3 comes from an AnimDef opcode DOA3 lacks, d2s.c), call the stage's
   impact. A `D2SPropsB` table in GuestStage {count, collider, inactive, impact}.
2. Simpler first step: trigger the bell / candelabra impact when a fighter's thrown
   landing (DOA3 slam) is within r + 0.5 of the prop, without changing the throw itself.

The same list feeds the move boundaries (section 8).

## 6. Replays

DOA3 replays play recorded frames (STAGE_SELECTION_AND_REPLAY.md 5); host statics are not
rewound. DOA2U keeps both tiers' stage state in its replay record:

| Record byte | Upper | Lower |
|---|---|---|
| +0x44 | low nibble E3BA60 (bell impact) | E3D900 (pew-hit fighter) \| E3D901 << 4 (pew) |
| +0x45 | E3BA61 (bell impact count) | bits 0-3: pews broken (0x782BC7) |
| +0x46 | E3BA62 (rail-hit fighter, SE 0x61 / 0x62) | E3D902 \| E3D903 << 4 (candelabra hit) |
| +0x47 | | bits 0-2: candelabras down (0x782052) |
| +0x48 | | low nibble E3D904 (wall-hit fighter, SE 0x6D) |

On playback DOA2U restores these each frame: a rewound bell rests (0x229AC0), a pew or
candelabra that is whole again clears its pieces, and `_UpdateLanding` resets the rubble
when a rewind puts the faller back above y 17 (stopping 0x4004).

Port, with the shared snapshot ring (STAGE_SELECTION_AND_REPLAY.md 5.4): per frame save
{bell angle state and count, clock time, pew bits, candelabra bits, the transition phase
and the faller's arrival frame}; particles (debris, rubble, dust, chips, pieces) are
re-run from the restored events or accepted as end state. The tier itself is in DOA3's
record (+0 StageBankIndex, +1 / +2 / +0x27 tier bytes, restored by 0x9A250); a replay
that crosses the fall flips the bank, runs SetupFloorAndWalls and so `d2s_after_floor`,
which today **resets the stage** (5.2): the lower's module must treat a playback flip as
"arrival", not as a round start. In replays: no rumble (0x2B6, 0x889), no pad output.

## 7. The fall, the tier pair, and risks

### 7.1 DOA2U against DOA3

| | DOA2U | DOA3 | Port |
|---|---|---|---|
| Wall hit -> state 4 | `ClassifyWallSplatOnWallHit` 0x103E30: 0x14 -> WallSplatState 4 | 0xA8EC0: 0xC / 0xD / 0x18 -> 4 when 0xABAE0 / 0xABB80 approve | clock wall 0x14 -> DOA3 0x18; approve the upper id |
| Fall allowed on the stage | `IsStageFallOverWallAllowed` 0x101B80 includes 0xC | 0xABAE0 / 0xABB80 (hits), 0xABB40 (wall throws) | approve the upper id in 0xABAE0 and 0xABB40 (as Koku An's 0x57, via `d2s_danger_stage`, DANGERZONE_PORT.md) |
| Splat reaction | `StartWallSplatReactions` 0x107550, DC-upper branch: FallingState FALLING, InStageFall, the faller reported at once, rotation clamped to **+-0xAAA** (15 deg; other stages +-0x1555), splat row 1 (`GetWallSplatMoveId(.., 1)`, Lorelei's row); a Burai Zenin test in the branch is dead | 0xA7990, Lorelei's branch (row 1) | run as Lorelei's (no row change); the clamp: a hand edit for the upper id, or accept 0x1555 (decide by hand test) |
| When state 4 is kept | `ProcessWallSplatAndSlamEffects` 0x107B60: hit / thrown toward the wall, impact pending, 0xDF3E18 clear; the companion loaded (`FUN_000C57A0`) or a cutscene; wall distance <= 3.0; **no fighter in the win pose at all on 0xC** (other stages: only the winner); the other fighter not in state 4 and not falling | 0xA8B10 | an edit like Koku An's `nk_fall_kept` for the upper id, with the win-pose rule and `IsTierPartnerLoaded` 0x7D660 for the companion test |
| Danger floor -> stage fall | `DetectStageFall` 0x107FD0 (nine probes over floor 15) | 0xA77B0 (Player +0x51 = 0xF over floor >= 8) | DOA3's own; floor 15 -> 8 |
| **The switch** | `UpdateWallAndFallingInteractions` 0x108200 case 0 / 1: **DC upper switches at once** (`ApplyStageTransition` 0x102DC0), with no wait for the faller to reach ground + drop as other stages | `ProcessStageTransition` 0xA72A0 case 0 / 1: the same rule survives as a **dead test** `StageBank[StageBankIndex] != 0xC && != 0x29` (DOA2U ids) | hand edit at that test: also skip the wait for the imported upper id (e.g. `d2s_switch_at_once()`) |
| The tier row | `GetTransitionData` 0x100E50 / `FindStageTransitionDefinition` 0x100ED0: entry 5 / 6, extra 0x6A7B28 = (0, -30, 17), LoadsOtherStage 1 | `FUN_000A8370`: rows of 12 bytes at 0x21FC58 by StageBank, extra rows of 0x14 bytes by tier 0xC59863 {x, y, z, u16 rotation, +0xE LoadsOtherStage, +0xF type, +0x10 custom position} | override 0xA8370 for the new ids: return a host row {0, -30, 17, 0, LoadsOtherStage 1} (one place, reusable by later pairs) rather than relocating 0x21FC58 |
| Slot flip | 0x102DC0: `CurrentStageSlot` 0x8783A9 ^= 1, fighters moved by the offset | `ApplyStageTierSwitch` 0xA8510: LoadsOtherStage -> `WaitForTierPartnerLoad` 0x7D4F0, `StageBankIndex` ^= 1, fighters moved | DOA3's, once the partner table (7.2) and 0xA8370 answer |
| Landing state | 0x108200 case 3: **DC lower waits until the faller's y <= 17.0**, then state 4 | 0xA72A0 case 3: tests only 0x3C (y < -15) and 0x35 (y < -63.35); other stages stay in 3 | hand edit in case 3 for the lower id: y <= 17 -> 9B243E = 4 |
| Airborne fall on the lower | 0x107FD0 has a DC case: a fighter with InStageFall on the lower whose other slot is DC upper, not in jump moves 0x33 / 0x34 / 0x37 -> `BeginAirborneStageFall` | 0xA77B0 dropped it | hand edit in 0xA77B0 for the lower id, or the module starts it at the switch |
| The other fighter's jump | `StartStageTransitionJump` 0x1027B0: no DC anchor (the jumper stays where the offset put it, 30 up); move **0x34** (0x1022D0) | 0xA6F80, target 0xA2AF0 | DOA3's; check the jump move DOA3 picks, and that the target is the faller's landing |
| Fall damage | `FUN_00101EC0`: **60** on the lower | DOA3's per-stage value (the twin of 0x101EC0, not yet located) | give the lower id 60 |
| The fall's camera | state 0x1B (`ProcessScriptedStageCamera` 0x32A90): 0x64A560 rows 147 / 148 {stage 0xD, TransitionID 0, any fighter}: `g_abDemonsChurchFallShotA` 0x649730 / `ShotB` 0x6497E8, 2 keyframes (0x5C) each, one picked at random | state 6 (0x21DD0) | as Koku An's `nk_fall_camera` (DOA2U's shots from DOA2.xbe written to the camera); generalise it into d2s first |
| Rounds after a fall | `0xC7F00` sets `CurrentStageSlot` only at fight setup; but the upper's round reset stops the lower's sounds (section 4), which suggests DOA2U returns to the upper | `ResetTierForRound` 0x76DD0 restores the upper (and d2s.c notes it zeroes the tier bytes at a fight's start) | **decision for the user after a hand test of DOA2U** |

The stage code's side of the switch (both tiers' modules):

* The lower's Init runs on arrival (`StageTransitionPhase != 0`): stops the upper's
  ambience, starts the arrival debris with the clock's hands at the real time and rumble
  0x2B6. In DOA3 the bank flip runs SetupFloorAndWalls -> `d2s_after_floor` -> the reset
  flag: the lower module must read DOA3's transition state (0x9B243E >= 0, or a flag set
  by the 0xA8510 path) to tell arrival from a round start.
* The faller arrives 30 m above the nave floor (upper y about 1.7 -> lower y about 31.7).
  The arrival debris follows it until y < 10; at y <= 17 the landing starts (rubble, dust,
  rumble 0x889, SE 0x66, broken floor object 0x678); the fighter lights switch at y >= 17;
  reverb 41 while falling, 40 after landing.
* Shared tier state (one host struct for both modules): the clock time, the transition
  phase and the faller, so that the lower's debris and the upper's reset agree.

### 7.2 The tier pair

Per STAGE_SELECTION_AND_REPLAY.md 6.2 / 6.3:

* two ids (the coordinator assigns them; adjacent is clearer), a file row each, the upper
  in the singles Stage Select lists only;
* `g_abStageTierPartner` 0x2FF818 relocated (`g_stage_tier`): upper -> lower, lower ->
  0xFE. Without it DOA3 reads past the table for ids >= 0x4E (stage 7 / 8 as partner);
* `AssignStageToSlots` 0x7CBA0 then loads the lower into the second slot at fight start;
  `WaitForTierPartnerLoad` 0x7D4F0 covers a late load;
* the sound bank on the upper id only (section 4);
* d2s: two StageDefs / GuestStages (one area each) and two modules that share state;
  `d2s_secondary()` already answers 1 for DOA2U 0x0D (section 8).

### 7.3 Risks and open questions

* **Morph flyers** (upper): DOA2U's morph runtime (PrepareMorphBlockRuntime 0x5DAA0,
  0x5DA10, 0x602F0) on dat section 2. Port it (a CPU blend of 3 targets) or bake the
  wing poses into frames. Cosmetic; can be left for later.
* **System B props** (section 5): new host plumbing; without it the bell never rings and
  the candelabras never fall.
* **Glow scene** (lower): 0x2768A0 renders its own scene into a full-res target; the
  current post-glow path is Yozakura's downsample.
* **Lens flares** (upper): the shared 0x276EE0 port is not done.
* **Ropes**: 0x2DC70 (curve drawing) is shared by both tiers.
* **Stencil object** (upper 0x229700): needs DOA3's fighter stencil bit.
* **SE bank** 555,160 bytes and `SE_RECS` 11 (shared core).
* **Rounds after a fall**: DOA2U behaviour to confirm by hand (7.1).
* **Start positions**: DOA3's default against DOA2U's (0, 3.36) on the upper (section 2).
* The lower dat's section 2 (15,744 bytes) is unidentified.
* The real-time clock: KeQuerySystemTime is UTC; the host should show local time (the
  Xbox converted it with its time-zone setting).

## 8. Danger zones and interaction rules

| Rule | DOA2U | DOA3 | Port |
|---|---|---|---|
| Fall wall | upper 0x14 (clock wall), `IsFallOverWallType` 0x102480 | 0x18 with approval | section 7.1 |
| Fall edges (0x105380 branch 3) | none for 0xC / 0xD | | none |
| **Move-dependent boundaries** (0x105380 branch 4, only while `GetBoundaryMoveRequirementMatch` 0x10B960 matches: an air throw or hold) | upper: prop circles only (`FUN_001016A0`: each active system-B prop is a circle of radius rx + 0.5, wall type 0x11; the bell: centre (0, 2.65), r 2.25). Lower: polyline set `g_abDemonsChurchLowerMoveBounds` 0x4409C8 (1 set, 12 points `g_flDemonsChurchLowerMoveBoundPoints` 0x440968 along x 3.4-4.2, z 9-22.5: the altar wing's east side) **and** the candelabra circles (r 1.25; a knocked one drops out); the nearer wins | 0xAA8C0 has polylines (0xAA6A0) and segments (Azuchi, 0xAA5C0), **no circles** | lower polyline: `move_bounds_src` case 0x0D {0x4409C8, 1}; circles: a new shape kind in `d2s_move_bounds` (or a host test after DOA3's in 0xAA8C0) fed by the system-B list, so inactive props drop out |
| Danger-wall group | `FUN_00101B10` includes 0xD | 0xABAE0 / 0xA8B10's slam switch | **inert on the lower**: it has no 0x14 / 0x15 / 0x26 walls, so state 4 and the "near a fall wall" slam (FUN_00105030) never arise; do not add the lower id |
| Secondary fall group | `CheckSecondaryFallOverStage` 0x101C00 includes 0xD: a thrown fighter meets a wall with no splat | 0x37 / 0x40 / 0x43 / 0x4C in 0xA7990 / 0xA8B10 / 0xABA50 | `d2s_secondary()` already answers 1 for 0x0D |
| Stage event group | `FUN_00101C70` includes 0xD: a kept slam 2 calls 0x14A380 | | the slam path is inert (as the danger group); the 0x1F splat path is the one that fires (below) |
| Stage event | 0x14A380, from 0x107B60: a splat (state 1) into a **0x1F / 0x20** wall with no prop; GroundSlamType 2 against 0x1F / 0x20 | none | host: on DOA3's splat (Player +0x40 -> 1), look up the hit wall's DOA2U type (a converted-wall -> DOA2U-type table kept by `ground_out`, as `s_floor2u` keeps floors) and call the module's rail-hit |
| Broken pew 0x22 | `GetPropWallType` -> row 9, FALLING at ground height | rows 9 / 10 kept, row 9 unused | section 5 |
| Damage floors | none | | none |
| Fall damage | 60 on the lower | | section 7.1 |
| Low walls | 0x17 / 0x1F under 1.2 (by height) | 0x14 / 0x15 (by type) | CUT; DOA3's close splat and row-7 bend apply (guide 8.5) |

The upper's front rail (0x1F, 0.89 tall) has the outside (floor 15 -> 8) behind it. It is
not a fall wall in either game; a fighter bent over it stays on the belfry. Hand-test
that DOA3's DetectStageFall never fires there (all nine probes would have to be over the
danger floor).

## 9. Implementation plan

1. Shared core first: the tier-partner relocation (6.2 of the selection doc), the 0xA8370
   override with host rows, `SE_BANK_MAX` raised (both slots' buffers) and `SE_RECS` 11,
   a converted-wall -> DOA2U-type table, system-B props (`D2SPropsB`) with circles in
   `d2s_move_bounds`, the glow-scene mode, and the generalised fall camera.
2. Two StageDefs (`SN`, `SN2`) and GuestStages; files, ids, file rows; Stage Select
   (upper, singles); bank on the upper id. Test each tier alone (`DOA3_YOZTEST_STAGE`).
3. Upper module: draw lists, fades, lights, clock (host time), bells, ropes (0x2DC70),
   flocks, spinners, sky, glow, then the flares and the flyers.
4. Lower module: draw lists, fades (PVX + cylinders), lights, reflected scene, candles,
   shafts, ropes, pews (system A, with the 0x22 row-9 hook), candelabras (system B), glow
   scene.
5. The fall: wall 0x14 -> 0x18, 0xABAE0 / 0xABB40 approval, the 0xA8B10 keep rule, the
   immediate switch at 0xA72A0, the case-3 y <= 17 rule, 0xA77B0's airborne fall, fall
   damage 60; then the arrival debris, landing, lights, reverb and camera.
6. Replays (section 6) and the rounds-after-a-fall decision.

Test switches in the shape of Koku An's: start the fight on either tier, put a fighter
against the clock wall and have the CPU hit it, ring the bell with a throw, break a pew.

## 10. Notes for the shared core / other agents

* **DOA2U `StartWallSplatReactions` 0x107550**: a DC-upper branch (rotation +-0xAAA, row 1,
  reported at once) and a dead Burai Zenin test inside it.
* **DOA2U `ProcessWallSplatAndSlamEffects` 0x107B60**: keeps state 4 on 0xC only when no
  fighter is in the win pose (others: only the winner); calls the stage event 0x14A380 on
  splats into 0x1F / 0x20 walls without a prop (all stages), and `NotifyStagePropImpact`
  0x14A350 (system B) on GroundSlamType 3 with a prop.
* **DOA2U `UpdateWallAndFallingInteractions` 0x108200**: case 0 / 1 switches at once for
  0xC (and when 0xDF3C6A == 2); case 3 waits for y <= 17 on 0xD (Crimson lower 15.218 on
  TransitionID 3). DOA3 0xA72A0 kept the 0xC / 0x29 test as dead code.
* **DOA2U `DetectStageFall` 0x107FD0**: a DC-lower `BeginAirborneStageFall` case that DOA3
  dropped.
* **DOA2U `FUN_00101EC0`**: per-stage fall damage (20 default, 60 DC lower, 40 / 50 White
  Storm lower, ...). Every tier-pair port needs DOA3's twin.
* **DOA2U `QueryStageBoundaryAndDangerWalls` 0x105380**: cases 0xC (circles only) and 0xD
  (polyline 0x4409C8 + circles). `FUN_001016A0` = system-B prop circles (rx + 0.5, type
  0x11). Aerial Gardens (0xA / 0xB, system B 0x752864) will need the same circle shape.
* **DOA2U `GetPropWallType` 0x1024F0**: 0xD per pew (0x13 / 0x22), White Storm upper 0x22,
  Prairie, Yozakura 0x20, Safari, Koku An.
* **DOA2U `GetStageSurfaceType` 0x14A4C0**: 0xC -> 4 (via `StageProps_Count4`), 0xD -> 0.
* **Two prop systems**: 0x6E3360 (system A, D2SProps) and 0x6E3480 (system B: 0xA, 0xB,
  0xC, 0xD, 0x47). The guide's props row and the plate of `CountCurrentStageProps` 0x14A290
  call 0x6E3480 Yozakura's table; Yozakura's 0x74EF7C is in 0x6E3360. Correct the guide
  (section 8 table and 13.x) and that plate when convenient.
* **DOA3 tier pairs' sound banks**: only the upper id has a bank (0x303B48), except
  0x3F / 0x43 which share 24.
* **DOA2U start positions** 0x693230 (21 entries {stage, SubStageID, angle, -, ptr}, default
  0x693414) are not ported for any imported stage.
* **`walls.py`-style tools**: DOA2U grids are x-major (`ix * count_z + iz`).
* Camera shots 0x64A560: rows of 20 bytes {keyframes, count, stage, TransitionID,
  fighter id}, -1 = any; 168 rows, the last (row 167, 0x64B26C) the catch-all
  {0x647388, 1, -1, -1, -1}.

## 11. Ghidra changes (DOA2.xbe, saved)

Functions created: 0x22ABA0, 0x22AC00, 0x22CD70, 0x231B60, 0x22CDD0.

Functions renamed, each with a plate ending "doa3-recomp: ...":

| Address | Name |
|---|---|
| 0x13F190 / 0x13F270 | `SetupGround_DemonsChurchUpper` / `SetupGround_DemonsChurchLower` |
| 0x22ABA0 / 0x22AC00 | `DemonsChurchUpper_GetBellCollider` / `DemonsChurchUpper_OnBellImpact` |
| 0x22AC30 / 0x2317E0 | `DemonsChurchUpper_OnRailHit` / `DemonsChurchLower_OnRailHit` |
| 0x22CD70 / 0x231B60 / 0x22CDD0 | `DemonsChurchLower_GetCandelabraCollider` / `_IsCandelabraDown` / `_OnCandelabraImpact` |
| 0x231B30 | `DemonsChurchLower_GetPewWallType` |
| 0x234BC0 / 0x234EC0 / 0x235400 | `DemonsChurchLower_ShatterPewPieces` / `_MoveBigPewPiece` / `_MovePewSeatPiece` |
| 0x22D470 | `DemonsChurchLower_ComputeImpactSpeed` |
| 0x22EAF0 / 0x22EC50 / 0x22EDD0 / 0x22FC70 | `DemonsChurchLower_StartDebrisChunksA` / `B` / `C` / `D` |
| 0x22F9C0 / 0x22FB10 | `DemonsChurchLower_StartDebrisClockHands` / `_StartDebrisFlakes` |
| 0x230210 / 0x230350 | `DemonsChurchLower_ArmRubbleGroup` / `_InitRubblePieces` |
| 0x2304A0 | `DemonsChurchLower_SpawnDustRing` (no references) |
| 0x2326E0 / 0x232290 / 0x2329F0 / 0x232DD0 | `DemonsChurchLower_MoveCandelabraBody` / `_BreakFallenCandelabra` / `_MoveCandlePiece` / `_MoveBouncingCandlePiece` |

Globals typed and named (`set_global`, with plates): `g_flDemonsChurchBellCollider`
0x781498 (float[7]), `g_flDemonsChurchCandelabraColliders` 0x781CF8 (float[21]),
`g_flDemonsChurchPewColliders` 0x781C78 (float[28]), `g_abDemonsChurchFallTransition`
0x6A7B28 (byte[24]), `g_abDemonsChurchFallShotA` 0x649730 / `ShotB` 0x6497E8 (byte[184]),
`g_abDemonsChurchLowerMoveBounds` 0x4409C8 (byte[8]),
`g_flDemonsChurchLowerMoveBoundPoints` 0x440968 (float[24]),
`g_bDemonsChurchUpperRailHitFighter` 0xE3BA62, `g_bDemonsChurchLowerRailHitFighter`
0xE3D904, `g_bDemonsChurchBellImpactCount` 0xE3BA61, `g_dwDemonsChurchPewPiecesWhole`
0xE3CB60.

Plate corrected: `DemonsChurchUpper_Init` 0x22C4B0 said "deform reset 0x276910(0)"; it is
the lens-flare reset.

The other `DemonsChurchUpper_*` / `DemonsChurchLower_*` / `DemonsChurch_*` names and
plates were already in the project and are used as they are. No shared function was
renamed or re-commented.

## Offscreen buffers and bloom (2026-12-23)

The rule for every stage is STAGE_IMPORT_GUIDE.md section 29. On this stage:

* **Offscreen buffers** (Xbox size x Reflection resolution):
  * None besides the bloom's.
* **Bloom**: upper: DOA2U's {div 4, threshold 0.3, TFACTOR 0.75}, slot 3 (0x22B240), ported. Lower: {div 4, threshold 0, TFACTOR 0.6} over a scene drawn into the bloom's own full-size target (0x236BC0: 0x2768A0 with the callback 0x2334B0), **not ported yet**: the core has no draw-into-target bloom.
