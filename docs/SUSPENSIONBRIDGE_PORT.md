# Suspension Bridge (DOA2 Ultimate) as a DOA3 stage: research notes and port spec

Follows [STAGE_IMPORT_GUIDE.md](STAGE_IMPORT_GUIDE.md) and the shape of
[RAYHOUSE_PORT.md](RAYHOUSE_PORT.md). The multi-area model is
[KOKUAN_PORT.md](KOKUAN_PORT.md)'s, and [DRAGONHILL_PORT.md](DRAGONHILL_PORT.md) has the
same stair mechanism and the same height-scale problem. This is a research-complete port
spec. Nothing is implemented yet.

The stage-specific DOA2U functions and tables named here are renamed and commented in the
DOA2.xbe Ghidra project (`SuspensionBridge_*`, `g_flSuspensionBridge*`). The plate
comments end with "doa3-recomp: <plan>". Shared functions (the bridge physics
0x13D760-0x13EEA0, 0x105380, 0x143B10, 0x1441B0, HandleStageFallThrowMoves, and so on) are
described here only. Their names and plates were not changed.

Suspension Bridge is a rope bridge over a gorge, with a river at the bottom. A fight
starts on the bridge (area 0). The deck sways and sags under the fighters: DOA2U rewrites
the area-0 ground every frame from a spring model. Three things move the fight down to a
lower area:

* a fighter knocked over a rope;
* a fighter knocked off either end of the bridge;
* a fall from the ledge, or a slide down the slope.

The lower areas are a ledge under the bridge, a slope, and the riverbank. A fifth area
(the whole riverbed in one ground) is reached only by TransitionID 9, which no fight
produces.

**DOA3 counterpart: none found.** None of DOA3's ground setups matches any of SB's five
areas (ref y, ranges and grid sizes were compared against Lorelei 0xDA580-0xDA800, Lost
World 0xDAD70-0xDAF50 and the other multi-area setters). DOA3 has no code that deforms
the ground: the only writers of `g_dwGroundGrid` 0x9B8110 are its setup functions. The
DOA3 disc data was not available, so the art was not compared by eye. The whole stage is
therefore new to DOA3: the bridge, its sway, and the five-area descent.

## Status

**Port (2026-12-09): `sb_boot` returns 1** (when DOA2.xbe's tables read). Compiled alone
(`check_stage.bat suspbridge.c`: no errors, no warnings); **not tested in a fight**. What runs
and what is left: section 12 (port state), section 13 (core changes needed).

| Step | State | Where |
|---|---|---|
| 1 Files, id 0x5D, row 0x1E, singles | done (coordinator's rows) | d2s.c, doa2u_stage.c |
| 2 Ground, walls, floors; 5 areas, 9-section dat | done in `k_stage` (maps below); per-area scales by the core | doa2u_stage.c |
| 3 Lights, fog, reverb | the core's rows; fighter lights by area: `sb_fighter_lights` (0x219A70) | suspbridge.c |
| 4 Sound | stage SE triggers 0x1F5 / 0x202 / 0x205 ported; bank / record limits are the core's | suspbridge.c |
| 5 Stage code | bridge physics, ground rewrite, planks, ropes, scenery, fades, flare, dust done; particles / animals left (section 12) | suspbridge.c |
| 6 Props | 2 trees (lower areas), impact -> SE 0x205 | suspbridge.c (`sb_props`) |
| 7 Area changes | D2STiers: next area (0x1441B0), landing (0x21F4F0), damage, T2 stair, ledge fall edges, fall shots; T5-T8 placement written (`sb_place`), not called by the core | suspbridge.c |
| 8 Danger zones | floor 15 -> 8 (areas 0, 1), ropes 0x14 -> 0x18, ends / ledge front -> 0xE, fall edges (area 1) | doa2u_stage.c, suspbridge.c |
| 9 Replays | bridge phase + SE choices per frame (`sb_replay`); area by the core | suspbridge.c |
| 10 Online | off | |

**Core (rollback.487, STAGE_IMPORT_GUIDE.md 23): built, but multi-tier work is PAUSED (the user, 2026-12-08), and nothing below is tested in a fight.** Built: up to 9 areas, the real area held host-side (`d2s_area`) while the tier byte stays 0 / 1, the per-area height scale (`g_d2s_hscale` in 0xDBE20 / 0xDBFF0 / 0xDC0E0). DOA2U's 0x21 cliff edges can map to DOA3's 0xE stage-fall-throw edge in the AreaDef; the default is off while paused. Multi-area data goes in `D2STiers` through `d2s_tiers_set` (next area, fall damage, landing, scripted fall shots, jump anchors, fall edges, stairs, immediate switch). Ready too: the per-frame ground rewrite (`d2s_ground_grid`, `d2s_ground_ref_y`) and the scales of 1000 / 341.3. Not done: the scripted placement for T5-T8 (`D2STiers.place`, reserved, not wired) and the skinned objects.

| Step | State | Where |
|---|---|---|
| 1 Files, T: names, a DOA3 id in 0x4E-0x5D, file row | not started (the coordinator picks the id) | d2s.c, doa2u_stage.c |
| 2 Ground, walls, floor (converter); 5 areas, 9-section dat | not started. **Needs:** 5 areas (`D2S_AREAS` is 2); **10 LNK sections** (`out_src[8]`); **per-area height scale** (512 / 341.3 / 256 in areas 1-4: the replayer ignores it, DOA3 has no scale field, and areas 2 and 4 do not fit a 12-bit cell at /1024) | doa2u_stage.c |
| 3 Stage Select row (singles lists only), art, flyby (1 entry); reverb; lights, fog | not started | d2s.c |
| 4 Sound: env_SB.wva (596,596 bytes) + 39 SE records / 38 emitters | not started. **Needs:** `SE_RECS` >= 39, `SE_EMS` >= 38, view-space emitters (965 / 966), and a bank over 0x36000 (shared core) | d2s.c |
| 5 Stage code: the effect inventory below | not started | new suspensionbridge.c (+ d2s_bridge.c for the shared physics) |
| 6 Props | 2 tree-trunk colliders in the lower areas; an impact gives a leaf burst | suspensionbridge.c, d2s.c (D2SProps) |
| 7 Area changes (wall / edge / floor falls; transitions 1-9) | not started; the main work (section 4) | suspensionbridge.c, d2s.c, gen hooks |
| 8 Danger zones: fall edges (area 1), fall-over ropes and open ends (area 0), the stair floor (area 2) | not started | suspensionbridge.c |
| 9 Replays | not started: bridge phase, area at the fall, SE choices | suspensionbridge.c |
| 10 Online | off (as the other imported stages) | |

## 1. Identity

| | |
|---|---|
| STAGE_ID | `STAGE_ID_SUSPENSION_BRIDGE` **0x39**. One id, 5 areas (SubStageID 0-4). Not a tier pair: all areas are in one xpr / dat. Note that **DOA3 also uses 0x39** for its own stage (STAGE_BEACH_EVENING \| STAGE_UNUSED_1, setters 0xDB130 / 0xDB1D0), so a grep for 0x39 in DOA3 gen finds DOA3's stage, not this one |
| Files | `StageFileIDs` 743 / 744 -> GameFileList 0xCD0001 / 0xCE0001 = datahdd.afs partition 1 entries **205 / 206**: `stage_SB.xpr` 5,662,720 bytes, `sSB_dat.bin` 382,980 bytes |
| Ambience bank | 0x693D90 + id * 2 -> file 1388 = `env_SB.wva` (datahdd.afs 414), **596,596 bytes** (over the 0x36000 bank buffer) |
| Callbacks | `StageDrawFuncTables` pointer at 0x6E2F78 + 0x39 * 4 (0x6E305C) -> 0x77B760: `SuspensionBridge_Init` 0x2234C0, `SuspensionBridge_UpdateAndDraw` 0x223790, `SuspensionBridge_Lifecycle` 0x220990 |
| Props | prop-interface pointer at **0x6E3360** + 0x39 * 4 (0x6E3444) -> 0x77B9C0: {count 0x19AA00 (returns 2), `SuspensionBridge_GetPropCollider` 0x21B960, IsDisabled 0x4BFD0, `SuspensionBridge_OnPropImpact` 0x2174A0}. The guide's base 0x6E3480 is wrong: Yozakura's entry 0x74EF7C is at 0x6E3360 + 0x30 * 4 |
| Code | 0x2174A0-0x223B7F, about 115 functions (0x223B80 is Aquarium's). 0x217450 (a camera-cut helper) is SB's |
| Footsteps | `GetStageSurfaceType` 0x14A4C0 -> `StageSurfaceSE_SuspensionBridge` 0x219A60 |
| Reverb | two room values, 86 and 160 (DOA2U reverb table). Pick by area, as Koku An's area reverb does |
| Flyby | 0x63FC68, 1 entry |
| Cutscenes that use the stage | 0x5E / 0x61 (Hayabusa / Kasumi Story), 0x71 (Zack / Leon Story; at frame 0x290 it starts dat section 6), 0x7E / 0x96 (intro phase), 0x90 (bridge wobble 0x13D940, special actor set) |

### The dat

The dat has a 12-slot section table, of which 9 slots are used. The whole dat fits the
1 MB dat region.

| Section | Offset | Size | Holds | Read by |
|---|---|---|---|---|
| 0 | 0x30 | 0x234C | area 0 ground {grid, wall verts, wall defs, end} | SetupFloorAndWalls 0x143B10 (SubStageID 0) |
| 1 | 0x237C | 0x3690 | area 1 ground | (SubStageID 1) |
| 2 | 0x5A0C | 0x2324 | area 2 ground | (SubStageID 2) |
| 3 | 0x7D30 | 0x42FC | area 3 ground | (SubStageID 3) |
| 4 | 0xC02C | 0x38E0 | area 4 ground | (SubStageID 4) |
| 5 | 0xF90C | 12,024 B | "PVX\0": bounding volumes per object (centre and radius at +0x10..+0x1C of each entry) | `SuspensionBridge_ProcessOccluderFades` 0x21BBA0 |
| 6 | 0x12804 | 8,692 B | an object animation track: count 0x16A (362 frames) x 0xA8 bytes (FUN_00277660 = count * 0xA8) | `SuspensionBridge_HandleLoadMessage` 0x21B0D0; played by `SuspensionBridge_ProcessCutsceneObject` 0x2199F0 in cutscene 0x71 |
| 7 | 0x149F8 | 297,600 B | the animals' 13 animation clips (nested offset table; 0x77D858 lists which entries) | `SuspensionBridge_InitAnimals` 0x221D30 -> 0xE3B960[13] |
| 8 | 0x5D478 | 908 B | the animals' root tracks (nested table; 0x77D938) | 0x221D30 -> 0xE3B900 |

The stage code reads sections 5-8 through `StageDataAddresses[slot][0]` + the section
offsets (+0x14, +0x18, +0x1C, +0x20). The LNK must therefore keep DOA2U's section order
for 5-8, or the code that reads them must be given the converted offsets (section 3).

## 2. Reachability

| Where | DOA2U | Port |
|---|---|---|
| Stage Select | entry 12 (0x6E23C4: name sprite 0x50047, preview 0x5001A). It is in the singles spans {0,16} and {0,21}, **not** in the Tag span {16,5} | singles rows only. DOA3's Stage Select variant arrays need a third imported singles stage (shared core) |
| Random, singles | pool 0x692BD0 includes 0x39 | add to DOA3's singles random pool |
| Random, Tag | pool 0x692BC8 {9, 0x37, 0x38, 0x33, 0x36} does **not** | leave out of Tag random |
| Story | random pool 0x692BA4 includes 0x39. Fixed fights in `StoryModeDefs` 0x692658 ([char][7] x 12 B; `CharacterIDToStoryID` 0x6959C0): **Zack fight 4** (vs Leon, cutscene 0x71), **Hayabusa fight 3** (vs Kasumi, 0x5E / 0x61), **Kasumi fight 3** (vs Hayabusa, 0x5E), **Leon fight 4** (vs Zack, 0x71). All have StageTransitionID 0, so they start on the bridge. The transition is applied in 0xC7F00 (`StoryModeStageProperties` 0x8A3838) | DOA3's Story has its own lineups. Optional: add to the Story / Time Attack pool 0x303488 |
| Menu / attract scroll | 0x670AE8 entry 8: {0x39, area 0, flags 0} | attract: optional |
| Start area | always area 0 (no menu path starts lower) | area 0 |
| Areas 1-3 | **by falling only**, in a fight (section 4) | via DOA3's fall machinery |
| Area 4 | only by **TransitionID 9**. `GetNextTransitionID` 0x1441B0 never returns 9. Only the cutscene bytecode op at 0x65BD0 (SubStageID = TransitionID = operand byte) can set it. Which cutscene does so was not found | **skip** (convert its ground but do not reach it), unless a cutscene is ported |

Round carry-over: DOA2U keeps SubStageID / TransitionID between rounds, so the next round
continues in the area where the last one ended (as on Dragon Hill). Koku An's d2s area must
be checked against DOA3's round reset. The user decides, as for Dragon Hill.

## 3. Ground

Setup functions: 0x142480 / 0x142560 / 0x142640 / 0x142720 / 0x142800 (0xE0 bytes each,
plain constant stores; the replayer's existing movss / C7 05 forms are enough).
`SetupFloorAndWalls` 0x143B10 picks one by SubStageID; area *a* is dat section *a*. There
is no second ("other") ground. Height = `(cell & 0xFFF) / HeightScaleFactor + refY + 1.0`;
floor = `cell >> 12`.

| Area | Cell | Height scale | Ref y | x / z range | Grid | Walls | Floors | Height span |
|---|---|---|---|---|---|---|---|---|
| 0 bridge | 0.5 | 1024 (rewritten at run time: **1000**, ref y -4.5) | -0.678 | -23.5..23.5 / -10.5..10.5 | 95 x 43 | 42: **0x14 x16** (the ropes along z ±1.25, x -9.86..9.51), **0x16 x2** (the open ends at x -9.86 / 9.51), 0xFE x24 | 0 only on the deck (x -9.5..9.0, z -1..0.5; 152 cells); 15 elsewhere | the deck; animated |
| 1 ledge | 0.5 | **512** | -20.073 | -19..18.5 / -30.5..10 | 76 x 82 | 74: 0x12 x21 (sides), 0x17 x10 (back, 0.8-3.4 tall), 0x1F x12 (2.3-3.4), **0x21 x8** (the front edge at z -4.7, height 0: open, as 0x16 in ClassifyWallSplatOnWallHit 0x103E30), 0xFE x23 | 0 at x -5.5..5, z -17.5..-5.5; 15 elsewhere | y -18.7..-17.6 (1.1) |
| 2 slope | 0.5 | **512** | -26.942 | -17.5..17.5 / -10..17 | 71 x 55 | 0x10 x42, 0xFE x16 | 0 (534), **6** (16, the line at z 7.5), **7** (267, z 8..16) | cells 71..3915, y -25.8..-18.3 (**7.5**). Read at /1024 it would be -25.87..-22.12 |
| 3 riverbank | 0.5 | **341.333** | -30.17 | -19..19.5 / -5.5..43.5 | 78 x 99 | 0x12 x49, 0x17 x9, 0x10 x8 (z ~7, height ~0), 0xFE x18 | 0 at x -4.5..6.5, z 7..32 | y -27.5..-24.8 (2.7) |
| 4 riverbed (all) | 0.75 | **256** | -30.17 | -19.5..19.5 / -29.25..43.5 | 53 x 98 | 0x12 x173, 0xFE x35 | 0 (665), 5 (222) | cells 60..3527, y -28.9..-15.4 (**13.5**) |

### Converter work (doa2u_stage.c)

* **Height scale.** `replay_ground` ignores field 1 (the height scale), and `ground_y` and
  the 1.2 wall cut divide by 1024. Areas 1 and 3 fit a 12-bit cell at /1024: re-encode
  their cells as `round((h - refY' - 1) * 1024)` with a new refY' (the area's minimum
  height). Areas 2 and 4 do **not** fit (7.5 and 13.5 m, against 4.0 m in 12 bits). DOA3's
  samplers (FUN_000DBFF0, FUN_000DC0E0, FUN_000DBE20) and setups have no scale field. Area 2
  needs a per-area scale in a hook on those samplers: the same need as Dragon Hill's areas
  3 and 5, so build it once in the shared core. Area 4 can be left unconverted while it is
  unreachable.
* **Walls**, as Koku An / Dragon Hill (`k_stage` maps):

  | DOA2U | DOA3 | Notes |
  |---|---|---|
  | 0x14 | 0x18 | the ropes: DOA3's full splat wall that can give the over-the-wall fall. Approve the new id in area 0 in 0xABAE0 / 0xABB40, as for 0x57 |
  | 0x16, 0x21 | 0xE | the bridge's open ends; the ledge's front edge |
  | 0x10 | 8 | |
  | 0x12 | 10 | |
  | 0x17, 0x1F | CUT | |
  | 0xFE | kept | |

* **Floors.**
  * 15 -> 8 (DOA3's danger floor); 0 is kept.
  * 6 / 7 -> 0 in DOA3's grid. DOA3's 6 is slippery and its 7 is damage, so the stair rule
    must read DOA2U's values through `doa2u_stage_floor_type`, as Dragon Hill's does.
  * 5 (area 4 only): map it when area 4 is made reachable.
* **Sections.** The LNK needs the 5 area grounds plus DOA2U sections 5-8 for the stage
  code: **9 sections + DOA2U's section 0 if the stage code reads it by number**, over
  `out_src[8]`. Area 0's ground must be at LNK section 0, because DOA3's
  `SetupFloorAndWalls` reads it there. `D2S_AREAS` must be >= 5.

## 4. Area changes

### 4.1 Which edge goes where

`GetNextTransitionID` 0x1441B0, SB case, runs when a fall starts:

* SubStageID != 0: returns `(SubStageID != 1) + 2`. So area 1 -> T2, and areas 2 / 3 / 4
  -> T3.
* On the bridge (SubStageID 0):
  * if the transition type is > 1, or the faller is not in a stage-fall throw (FUN_001020D0):
    * x > 4.5: z <= 0 -> **T6**, else **T5**;
    * x < -3: z > 0 -> **T7**, else **T8**;
  * then z > 0 -> **T4**, else **T1**.

`SetupSubStage` 0x144660 maps TransitionID to the area:

| TransitionID | Area | How it is reached | Fall damage (FUN_00101EC0) |
|---|---|---|---|
| 0 | 0 bridge | round start | |
| 1 | 1 ledge | over a rope on the -z side | 50 |
| 4 | 3 riverbank | over a rope on the +z side | 50 |
| 6, 8 | 1 ledge | off the +x / -x end, -z side | 30 |
| 5, 7 | 3 riverbank | off the +x / -x end, +z side | 30 |
| 2 | 2 slope | off the ledge's front edge (area 1 -> 2). **A stair transition** (`IsStairTransition` 0x101D60: SB returns true for T2 only) | 20 |
| 3 | 3 riverbank | down the slope (area 2 -> 3) | 20 (default) |
| 9 | 4 riverbed | cutscene only | |

The damage is applied from `GetDamageToApply` 0x10CFB6 and `ApplyDamageToFighters`. DOA3's
case is in 0xA68C0.

**What starts each fall:**

* **Area 0, ropes (T1 / T4).** `IsStageFallOverWallAllowed` 0x101B80 allows SB only in
  SubStageID 0. A hit or wall throw into a 0x14 rope gives the over-the-wall fall.
  `StartWallSplatReactions` 0x107550, SB case: `GetWallSplatMoveId` row 9, then Y snapped to
  the ground (SampleHeightSimple). DOA3: 0x18 walls approved in area 0; `StartWallSplatReactions`
  0xA7990's branch fed with row 9. Check `IsFullWallSplatType` 0xAB240 for the new id.
  * QueryWall 0x1472C0: on SB, walls 0x14 / 0x15 / 0x26 report outY = 1.0.
  * QueryWallForRange 0x147960: SB's fall-over walls count as full (dz = 1.0).
* **Area 0, open ends (T5-T8).** Past x ±9.5 the floor is 15 behind a 0x16 (open) wall, so
  the danger floor starts the stage fall (DetectStageFall 0x107FD0; DOA3 0xA77B0). Then
  `UpdateWallAndFallingInteractions` 0x108200 calls FUN_00107030 for T5-T8 when the faller
  is not throwing or holding:
  * it places the faller at (6, 3) / (6, -3) / (-6, 3) / (-6, -3), Y 1.3 or 1.4, with
    rotation 0x6000 / 0xA000 / 0x2000 / 0xE000;
  * FUN_00104090(f, 2) starts a ledge-fall reaction (table 0x6A81FC row 2);
  * it sets 0xDF3C60[f] = 1 and NoMove.

  The camera is state 3, a scripted animation. FUN_0002F2E0 picks script 0x65/0x66,
  0x67/0x68, 0x69/0x6A or 0x6B/0x6C (one of each pair at random through a FUN_000D93F0
  bit); FUN_0002F120 selects it (it also gives script 0x1D5 for T1 in cutscene 0x90).
  During T5 the faller's bone crossing y -5.5 spawns debris and SE record 0x1FF
  (`SuspensionBridge_ProcessBridgeEndFallEffects` 0x21C910). T6 / T8 also set up an
  actor at (3.36, -19.25, -9.75) / (-3.7, -19.25, -10) (`SuspensionBridge_ProcessBridgeEndCamera`
  0x21F220).
* **Area 1 (T2).** The floor is 15 past the 0x21 front edge, so DOA3's danger floor works
  as on the bridge. `QueryStageBoundaryAndDangerWalls` 0x105380, SB case for area 1, calls
  `QueryFallEdgeShapes` 0x101620 with the three segments in
  `g_flSuspensionBridgeLedgeFallEdges` 0x440DF8:
  * (4.0, -6.25)-(4.5, -1.0);
  * (-4.5, -2.0)-(-4.0, -3.0);
  * (-4.0, -3.0)-(-3.75, -6.25).

  These are wall type 0x19 with the air velocity reflected: port them as Koku An's
  `fall_edges` (v -= 1.5 n). SB has no move-dependent boundaries.
* **Area 2 (T3), the slope.** This is a stair transition (T2):
  * `HandleStageFallThrowMoves` 0x10EBE0: on the landing move, if both fighters stand on
    DOA2U floor 6 / 7, FUN_00102DC0 carries both down the slope to area 3;
  * `UpdateWallAndFallingInteractions` 0x108200: on a stair transition, a fighter more
    than 1.0 above the ground starts `BeginAirborneStageFall`.

  FUN_00146360 (area 2's stair line, 0x6E2900 = {-4.75, 7.25, 0, 0}) always returns 0 for SB.
  DOA3's counterpart of 0x10EBE0 was not located (Dragon Hill's notes). Port the rule as a
  d2s hook shared with Dragon Hill.
* **Areas 3 / 4.** No further falls (`IsStageFallOverWallAllowed` is false; no fall edges).

Other SB cases in shared code:

| Function | SB behaviour |
|---|---|
| `GetCellTypeAt` 0x146AA5 | in sub 0 with no undulation data -> 0xF |
| `SampleHeight` 0x146E90 / 0x146920 | with no undulation data -> FUN_00149E20, which returns 0 |
| FUN_0014A380 (stage event on wall splat) | -> `SuspensionBridge_HandleWallSplatEvent` 0x21BA00 |
| FUN_0014AF60 (nearest transition point) | -> `SuspensionBridge_GetNearestTransitionPoint` 0x21F4F0 |
| FUN_00064170 | blend dest ONE |

`InitStageCollisionData` 0x144F70 calls `SetupSubStage` + `SetupFloorAndWalls`, and for SB
FUN_0013EE70 (bridge init). Its callers include the replay start 0xE6AF0, the net code
0x100310, and the predictor FUN_00145080 / 0x1470E0.

### 4.2 The switch, the camera and the other fighter

| Piece | DOA2U | DOA3 | Port |
|---|---|---|---|
| Drop offset | `TransitionDefinitions` 0x6A7E98 row 21 (0x6A7F94) = {0x39, type 2, **offset 1.0**} | 0xA8420 reads table 0x21FC58 (Koku An: 0) | 1.0 for the SB id (override or relocated row) |
| Tier switch | 0x108200 case 0/1; SetupSubStage 0x144660; SetupFloorAndWalls | `ApplyStageTierSwitch` 0xA8510 | override as Koku An's `nk_tier_switch`: `d2s_set_area(SetupSubStage(T))`, TransitionID from `GetNextTransitionID`'s rule above |
| Landing point | `SuspensionBridge_GetNearestTransitionPoint` 0x21F4F0. T4 -> nearest of `g_flSuspensionBridgeRiverbankLandingPoints` 0x77D228 (9 points, x 2..-2, y -25, z 10 / 11). T1 -> nearest of `g_flSuspensionBridgeLedgeLandingPoints` 0x77D2B8 (y -18.5, z -8 / -9). Stage-fall throwers get x 2.5 / -2.0 directly | PredictStageFallLanding 0xA1F00 | read the tables from DOA2.xbe; give DOA3's landing these points |
| Fall camera (T1 / T2 / T4) | `SelectCameraStateForBattlePhase` 0x3C8D0 -> state 0x1B `ProcessScriptedStageCamera` 0x32A90, table 0x64A560 {script, keys, stage, trans, fighter}. **T1**: Hayabusa / Tengu (FUN_001020D0) 0x649FC0, generic 0x648AD8 / 0x648B38. **T4**: Hayabusa / Tengu 0x64A020, generic 0x648B98 / 0x648BF8. **T2**: 0x648968 / 0x648A20 (2 keys each). **T3**: no rows | state 6 (0x21DD0) | port DOA2U's shots into 0x21DD0, as Koku An's `nk_fall_camera` |
| Transition camera | `ProcessStageTransitionCamera` 0x33780: T2 -> mode 0x12, T3 -> 0xFFFF, else 0; run-time table 0x646A60 (FUN_0002F5E0) -> state 0x13 | | follow per T |
| Bridge-end camera (T5-T8) | state 3 script (above) | none | host-side scripted camera; port with T5-T8 |
| Other fighter's jump | FUN_001022D0 (from `StartStageTransitionJump` 0x1027B0) uses **move 0x37** when PreviousTransitionID == 0, else 0x33. `InitStageTransitionJump` 0xF39E0 uses vertical speed **-20** (x 0.006) from the bridge instead of 10 | 0xA6F80 / 0xA2AF0 | jump move and speed by PreviousTransitionID |
| Stage-fall throws | table 0x6A8210 (24 B rows): Hayabusa 0x150 / 0x19C / 0x1AA / 0x1B8 (+ 2 rows with 0xFFFF), Tengu 0x12D | DOA3's own list | Hayabusa's DOA3 throw ids; Tengu is not in DOA3 |

### 4.3 Mapping onto DOA3's multi-tier machinery

Following the rule "same mechanism in DOA3 -> feed it DOA2U's data":

| DOA2U mechanism | DOA3 equivalent | What to feed |
|---|---|---|
| Fall over a rope (0x14, sub 0 only) | over-the-wall fall on 0x18 walls, approved in 0xABAE0 / 0xABB40; `StartWallSplatReactions` 0xA7990 | the SB id in area 0, splat row 9 |
| Open end / open edge (0x16, 0x21) + floor 15 | wall 0xE + danger floor >= 8; `DetectStageFall` 0xA77B0 | converted walls / floors |
| Fall edges (0x105380) | none (Koku An's `fall_edges`) | the 3 segments, area 1 |
| Tier switch / area load | `ApplyStageTierSwitch` 0xA8510 | override: SetupSubStage's table, d2s_set_area |
| Drop offset | 0xA8420 / 0x21FC58 | 1.0 |
| Fall damage | 0xA68C0 | 50 / 30 / 20 |
| Next area | 0xDBCC0 (next-area case) | GetNextTransitionID's SB rule |
| Fall camera | state 6 0x21DD0 | the 0x64A560 rows for SB |
| Other fighter's jump | 0xA6F80 / 0xA2AF0 | move 0x37 / 0x33, speed -20 |
| Stair slide (T2, floor 6 / 7) | not found | d2s hook (shared with Dragon Hill) |
| Bridge-end placement (T5-T8, FUN_00107030) | none | host code: placement, ledge-fall reaction row 2, camera script |

The tier-partner table 0x2FF818 has an out-of-range read for ids >= 0x4E
(STAGE_SELECTION_AND_REPLAY.md). SB is a single id, so it needs only "no partner".

## 5. Effect inventory

SB keeps its state in globals at 0xE3B000-0xE3BA30, and in work areas carved from
`StageDataAddresses[slot][2]` with the bump pointer 0xE3B8E8[slot].

**Lifecycle** 0x220990: message 1 -> `SuspensionBridge_HandleLoadMessage` 0x21B0D0, which:

* carves the work areas at +0x400C, +0x839C, +0xEBE4, +0xF244, +0x10784;
* takes the section-6 pointer (FUN_00277660);
* 0x217DA0: fills a 60-entry u16 table at 0xE3B180 from 0x77C7E8 (entries 0x31-0x39 are
  special cases);
* 0x219F70: more carving (0xE3B404..0xE3B410, 0xE3B000, 0xE3B710), and it sets vertex
  bytes 0x9C-0x9F and 0x0C-0x0F to 1.0 in objects 0x1B and 0x14.

**Init** 0x2234C0:

* 0x218750, 0x21EAE0, 0x217FE0 (render flags, object +0x424), 0x2188E0, 0x2190B0, 0x2197F0,
  0x218D80, 0x220AD0;
* 0x14A9C0(0x77BA50, 12 cylinders): the cylinder occluders;
* lens flare reset 0x276910;
* 0x26F1D0: spray / mist setup (shared StageFx);
* 0x2198A0;
* `SuspensionBridge_InitAnimals` 0x221D30;
* `SetXPRObjectRenderFlags` on the objects at +0x2E4 / +0x450.

**UpdateAndDraw** 0x223790, in order:

| # | Function | What it does | Port |
|---|---|---|---|
| 1 | phase byte `g_bSuspensionBridgeIntroPhase` 0xE3BA21 | from cutscenes 0x7E / 0x96 and the flyby (IsStageSelectFlybyRunning and 0x87D488 < -7 -> 2); picks object sets in 0x217590 | d2s state |
| 2 | reset on work +0x87 | 0x218920, 0x2197F0, 0x2190B0, clear 300 entries at 0xE3B940 + 0x302C, 0x217FE0 | reset path |
| 3 | `SuspensionBridge_SyncNetState` 0x21AFD0 | net stage state | off |
| 4 | 0x21D710 | per-fighter state copy (0xE3BA24, 0xE3B200 / 0xE3B300) | with 5 |
| 5 | `SuspensionBridge_RecordFighterBoneHistory` 0x218E90 | a 10-frame ring of 6 bones per fighter (0x77CCD8), with the distance each frame; feeds the animals' startle test (not when frozen) | with the animals |
| 6 | stage matrix | world + (0, 1, 0) -> 0xE3B730; 4 `ActiveLightDesc`s saved at 0xE3B5A8 | |
| 7 | lens flare | occlusion 0x2775B0(0x77B808); drawn in step 22 (slot 5) | shared lens flare (Miyama / Aquarium also need it) |
| 8 | `SuspensionBridge_ProcessImpactEvent` 0x21BAC0 | consumes 0xE3B8E1: prop impact (prop \| 4) or wall-event point (idx \| 8); a leaf burst of radius 3 there (`SuspensionBridge_SpawnLeafBurst` 0x219250) and the shared positional SE 0x205 at the fighter (FUN_0026A800 / 0x26A770) | effect hook |
| 9 | fade lists | 0x77B7A0 (22 objects) and 0x77B7CC (28, not in area 3) through FUN_00288C00(..., 0x702) | d2s fades |
| 10 | `ProcessCylinderOccluderFades`(0x77BA50, 12), then `SuspensionBridge_ProcessOccluderFades` 0x21BBA0 | 17 occluder fades (0x77BBD4) against dat section 5's bounding volumes, on the camera-to-fighter lines; rate 1.0 on a cut, else 0.1 | as other stages |
| 11 | lower areas only (SubStageID != 0) | shared spray family 0x26D7D0 / 0x26EF50 / 0x26DD60 / 0x26E5B0 (the river mist) | shared StageFx (d2s_fx) |
| 12 | 0x21BE50, 0x2174C0 | object draws with fades (0x77BBD4 / 0x77BCD4) | |
| 13 | 0x21F020 | random ambient leaf bursts (0x219250 / 0x218A50) | particles |
| 14 | `SuspensionBridge_DrawBridgeObjects` 0x217590 | 15 instances of object 0xE1 (table 0x77C4F0, faded); the skinned bridge objects 0x9C-0x9F and 0xC1 / 0xC2 with the plank matrix palettes 0x855C10 / 0x857510 (FUN_00287F10); object 0x2E opaque | skinned draw with the bridge matrices |
| 15 | 0x21D7C0 | `SuspensionBridge_ProcessDebrisChunks`: 256 debris chunks at 0xE3B718 (gravity 0.00272; ground by FUN_001470E0 for the chunk's area) | particles |
| 16 | 0x218960 | debris draw (0x77CCA0) | particles |
| 17 | `SuspensionBridge_ProcessBridgePlanks` 0x217F00 | the shared bridge physics: 0x13EB70 (per frame) / 0x13EE40 / 0x13EEA0 (plank matrices) | **d2s_bridge.c** (section 5.1) |
| 18 | 0x21C910 | `SuspensionBridge_ProcessBridgeEndFallEffects` (T5-T8); debris via `SuspensionBridge_SpawnFallDebris` 0x21C020; falling pieces `SuspensionBridge_ProcessFallingPiece` 0x21CCC0 (SE 0x200 on impact) | with T5-T8 |
| 19 | 0x218480 | rope / hand-rail draw with matrices (0x77C894) | with the bridge |
| 20 | opaque lists | 0x77B76C (17) and 0x77B790 (8, not in area 3); 0x21EC00 (sin / cos waving: plants or water), 0x21ED80 (billboards); objects +0x2D4, +0x2DC, +0x2D8 (faded by 0x77BC44) | |
| 21 | `SuspensionBridge_ProcessBridgeEndCamera` 0x21F220, `SuspensionBridge_ProcessAnimals` 0x223610 | the T6 / T8 actor; **8 bone-animated animals** in the lower areas (AI 0x222F00, animation 0x222080, draw FUN_000E19B0; spawn points `g_flSuspensionBridgeAnimalSpawnPoints` 0x77E0B0: 2 ledge, 3 slope, 3 riverbank; they wander, keep off walls and startle from fast fighter motion) | cosmetic; late step |
| 22 | `SuspensionBridge_ProcessWaterSplashes` 0x21E190, 0x21E000, 0x21E580, 0x21E9A0, 0x21E6C0 | river splashes (SE record 0x1EC), ripples and drops (0x21DC50 / 0x21E7D0) | particles + SE |
| 23 | `SuspensionBridge_ProcessStageSE` 0x21B1F0 | section 6 (sound) | d2s SE |
| 24 | extra effects | slot 0 `SuspensionBridge_DrawLights` 0x2209B0; slot 1 0x21B180 -> 0x219120 (leaf draw, additive); slot 3 0x21B190 -> 0x219580 (leaf draw, camera-facing); slot 5 0x21B1A0 (lens flare draw 0x276EE0 + `SuspensionBridge_ProcessCutsceneObject` 0x2199F0) | DOA3 extra-effect slots |
| 25 | counter 0xE3B944 mod 10; `SuspensionBridge_ProcessAmbientSE` 0x219A70 (0x149FE0 / 0x14A050 by area) | | d2s SE |

Shared draw helpers: blend dest ONE (FUN_00064170), FUN_00288C00 (faded draw),
`DrawObjectEx`, FUN_00287F10 (skinned draw with a matrix palette).

### 5.1 The bridge (shared physics, 0x13D760-0x13EEA0)

This engine is outside SB's code range and is shared. It is documented here and was not
renamed.

| Item | Value |
|---|---|
| Config 0x6E26DC | from (-15, 0.5, 0) to (15, 0.5, 0), width 2.5, 60 segments of 0.5, sag factor 2.0 |
| 0x6E270C | {1.0, period 0x1E0 = 480 frames (in FIGHT), 0.5, 0.2, 0.2, 0.5} |
| Weights 0x6E2728 | per FighterId (e.g. Bass / Tengu 8, Leon / Bayman 6, Kasumi / Ayane 2) |
| Constants | 0x6E2748 = 0.008, 0x6E274C = 0.1, 0x6E2750 = 0.002 |
| State | per slot at 0xE0D468 + slot * 0x88; float pool 0xE0CC68; fighter loads 0xE0D580 (+0x40 each) |

| Function | Role |
|---|---|
| 0x13DCA0 | per-fighter load: by state, mount, throws, win pose, cutscene 0x61 |
| 0x13D870 | phase advance (only when TransitionID is 0) |
| 0x13DED0 | load positions -> segment indices |
| 0x13DFD0 | sag curve (cubic + cos oscillation) via 0x13D9B0 |
| 0x13E170 | spring step (clamps 0.1 / 0.02 / 0.04) |
| 0x13E3C0 | twist curve |
| 0x13EAE0 | step. In replay, the phase comes from the record (+0x62) and is interpolated; live, it is recorded into ReplayData +0x62 |
| 0x13EB70 | per frame; calls 0x13DB00 when TransitionID is 0 |
| **0x13DB00** | **rewrites the area-0 ground every frame**: sets HeightScaleFactor = 1000 and ReferenceY = y0 - 5 (-4.5); each cell = clamp(0..0xFFF, (sag(x) + 4 + twist(x) * clamp(z, ±1.5)) * 1000), keeping the floor bits |
| 0x13E520 | copies the vertices of XPR objects 0xA4 / 0xA5 (the ropes) to stage data +0x30000 |
| 0x13E660 | rewrites the ropes' vertex y (±1.25) |
| 0x13EC00 / 0x13EEA0 | plank matrices into 0x855C10 |
| 0x13EDB0 / 0x13EE40 / 0x13EE70 | init / reset (0x13EE40 is also called at a win pose in replays, from 0xE67D1) |
| 0x13D940 | the cutscene 0x90 wobble |

**DOA3 has no ground writer.** The port runs this model on the host and writes DOA3's
guest ground grid (`g_dwGroundGrid` 0x9B8110) each frame. DOA3 has no scale field, so it
re-encodes at /1024 with DOA3's ref y set to -4.5, so that the heights equal DOA2U's.
The deck's span is under 4 m. Two more pieces belong to the bridge:

* the rope vertex rewrite (0x13E520 / 0x13E660) goes through d2s_deform.c (vertex
  patching of XPR objects);
* the plank matrices feed the skinned draw (step 14).

Rebuild DOA3's ground caches if its samplers keep any.

## 6. Sound

* **Bank.** `env_SB.wva`, 596,596 bytes: over `SE_BANK_MAX` 0x36000 (shared core, as Miyama
  / Aquarium).
* **SE row.** 0x7AD248 + 0x39 * 12 = {22, 28, 28}:
  * records 479-517 (**39**);
  * emitters 943-980 (**38**);
  * SEs 0x4000-0x401C.
* **What the records need.** Records use opcodes 16 / 18 / 19 (surround conditions).
  Emitters **965 / 966 are view-space** (view 1), which d2s.c rejects today. Record 480 is
  on emitter 943 (the bridge, 0x4000); record 491 is on 950 (atten 1).
* **Triggers** (`SuspensionBridge_ProcessStageSE` 0x21B1F0):
  * area 0: record **0x1F5** at the bone of a stunned or thrown fighter within 0.5 of the
    deck (bridge impact);
  * the transition-jump SEs, chosen by `IsStageTransitionJumpMove` and FUN_0002F0C0;
  * area 2: records **0x1F9 / 0x202 / 0x203**, keyed to moves 0x1FF / 0x245;
  * area 3: 0x203 / 0x202;
  * on reset it stops emitters 0x3B5, 0x3C1-0x3C4, 0x3C7, 0x3CD, 0x3CE, 0x3D0-0x3D3 and
    records 0x1F8 / 0x1FD / 0x202.

  Other records: 0x1EC (splashes), 0x1FF (bridge-end fall), 0x200 (falling piece), plus
  the positional SEs 0x204 / 0x205.
* **Replay-stable choices.** The SE choices are written to ReplayData +0x47..+0x4B and read
  back in playback.
* **Footsteps:** `StageSurfaceSE_SuspensionBridge` 0x219A60.
* **Ambience:** `SuspensionBridge_ProcessAmbientSE` 0x219A70 by area (0x149FE0 / 0x14A050).
* d2s.c's interpreter needs `SE_RECS` >= 39 and `SE_EMS` >= 38.

## 7. Props and danger zones

* **Props.** The table is at 0x77B9D0 (stride 0x30):
  * prop 0 at (0.746, -27.583, 23.493), radius 0.225, height 4.0, with an extra box;
  * prop 1 at (2.046, -26.637, 15.150), radius 0.225, height 4.

  Both are in the lower areas (trees). `SuspensionBridge_OnPropImpact` 0x2174A0 sets
  0xE3B8E0 = fighter and 0xE3B8E1 = prop | 4. The result is a leaf burst + SE; nothing
  breaks.
* **Wall event.** FUN_0014A380 -> `SuspensionBridge_HandleWallSplatEvent` 0x21BA00, lower
  areas only. It picks the nearer of `g_flSuspensionBridgeWallEventPoints` 0x77BA30
  ((-4.147, -12.792, -14.973), (2.977, -12.977, -16.348)) and sets idx | 8: a leaf burst
  from the trees above the ledge. This needs the same wall-event hook on DOA3's
  splat / slam that Downtown, Miyama and Dragon Hill need.
* **Danger zones:**
  * the fall edges (area 1);
  * the danger floor 15 (areas 0 and 1);
  * the stair floors 6 / 7 (area 2).

  There is no damage or water floor and no move boundary.

## 8. Replays

* **DOA2U.**
  * The bridge phase is recorded at ReplayData **+0x62** and interpolated in playback
    (0x13EAE0).
  * The SE choices are at **+0x47..+0x4B**.
  * The replay start (0xE6AF0) reruns `InitStageCollisionData`, so the replay starts in
    the area of its first frame.
  * At a win pose in replay, 0x13EE40 resets the bridge loads.
* **DOA3.** DOA3 records frames (ReplayRecordFrame 0x99F10 / ReplayPlayFrame 0x99D00), and
  `ReplayApplyStageState` 0x9A250 reruns `SetupFloorAndWalls`. The port's job:
  * record per frame {SubStageID / TransitionID, bridge phase and the spring state (or
    enough of it to re-run), the SE choice bytes};
  * at the replay start, restore the area and bridge state of the first frame. A fall
    replay that starts on the bridge must switch areas at the same frame. Either take the
    switch from the re-run fight (DOA3's tier switch), or force it from the record;
  * at the end, restore the live state;
  * reseed a host RNG per replay for leaf bursts, debris and animals.

## 9. Build order

1. Files, id, select row (singles), flyby, sound bank (needs the bigger bank and SE limits).
2. Area 0 with a **static** deck:
   * the converted ground;
   * ropes 0x14 -> 0x18, approved in area 0;
   * the ends 0x16 -> 0xE;
   * floor 15 -> 8.

   Check that rope hits give the over-the-wall fall, and that nothing crashes when it
   starts.
3. Areas 1 and 3 through T1 / T4: the 0xA8510 override (`d2s_set_area`), drop offset 1.0,
   landing points, fall damage 50, the 0x21DD0 camera shots, jump move 0x37 / speed -20.
   Areas 1 and 3 need only the re-encode (no scale hook).
4. Area 1 -> 2 (T2): fall edges, the 0x21 edge, damage 20.
5. Area 2 -> 3 (T3): the per-area height-scale hook on DOA3's samplers (shared with Dragon
   Hill), then the stair rule (floor 6 / 7, both fighters) and the airborne rule.
6. The bridge physics (d2s_bridge.c): the ground rewrite, the rope vertices
   (d2s_deform.c), the plank matrices and the skinned draw, the replay phase.
7. The bridge ends (T5-T8): placement, ledge-fall reaction row 2, the state-3 camera
   scripts, debris and SE, damage 30.
8. Effects: lens flare, fades / occluders, leaf bursts (props, wall events), debris,
   splashes, river mist, lights, SE triggers.
9. Replays (section 8), round carry-over (the user's decision).
10. Animals (cosmetic), the cutscene-0x71 object track. Area 4 stays unreachable.

## 10. Notes for the shared core / other agents

* **Ground height scale.** Per-area scale (512, 341.3, 256) and the 12-bit range: a hook
  on DOA3's samplers FUN_000DBFF0 / FUN_000DC0E0 / FUN_000DBE20, as Dragon Hill needs.
  `replay_ground` must read field 1. `ground_y` and the 1.2 cut must use it.
* **A run-time ground writer** (the bridge): DOA3 has none. If the samplers cache anything,
  give them an invalidate. The re-encode needs DOA3's ref y to be writable per frame.
* **Areas and sections:** `D2S_AREAS` >= 5, `out_src` >= 9-10, `D2S_COUNT` + 1.
* **Sound:** `SE_RECS` >= 39, `SE_EMS` >= 38, view-space emitters, a bank over 0x36000.
* **Stair rule** (HandleStageFallThrowMoves 0x10EBE0 / IsStairTransition 0x101D60): one d2s
  hook for SB T2 and Dragon Hill T3 / T5.
* **Wall-event hook** (FUN_0014A380 -> stage function) on DOA3's splat / slam: SB,
  Downtown, Miyama, Dragon Hill.
* **Lens flare** (0x276910 / 0x2775B0 / 0x276EE0), **spray / mist** (0x26F1D0 family),
  blend ONE (FUN_00064170): shared StageFx.
* **Skinned stage objects** with a stage-owned matrix palette (FUN_00287F10): the bridge.
  The animals use the fighter-style animation players FUN_000E1820 / 0xE18C0 / 0xE1970 /
  0xE19B0.
* **Stage Select:** a third singles-only imported stage in the variant arrays; not in the
  Tag lists.
* **The tier-partner table** 0x2FF818: the out-of-range read for ids >= 0x4E.
* **The guide's prop table base is wrong:** use 0x6E3360, not 0x6E3480.
* **Shared DOA2U functions read here and not renamed** (plates left to their owners):
  0x101B80, 0x101D60, 0x101EC0, 0x1020D0, 0x1022D0, 0x1027B0, 0x104090, 0x105380,
  0x107030, 0x107550, 0x108200, 0x10EBE0, 0x1441B0, 0x143B10, 0x144660, 0x144F70,
  0x1472C0, 0x147960, 0x146AA5, 0x146E90, 0x14A380, 0x14AF60, 0xF39E0, 0x2F120, 0x2F2E0,
  0x33780, 0x3C8D0, and the bridge physics 0x13D760-0x13EEA0. Their SB cases are listed in
  sections 4 and 5.1.

## 11. Ghidra changes (DOA2.xbe)

**Functions renamed**, each with a plate ending "doa3-recomp: ...":

| Address | Name |
|---|---|
| 0x21BA00 | `SuspensionBridge_HandleWallSplatEvent` |
| 0x21F4F0 | `SuspensionBridge_GetNearestTransitionPoint` |
| 0x21B0D0 | `SuspensionBridge_HandleLoadMessage` |
| 0x21B1F0 | `SuspensionBridge_ProcessStageSE` |
| 0x217F00 | `SuspensionBridge_ProcessBridgePlanks` |
| 0x217590 | `SuspensionBridge_DrawBridgeObjects` |
| 0x219250 | `SuspensionBridge_SpawnLeafBurst` |
| 0x21BAC0 | `SuspensionBridge_ProcessImpactEvent` |
| 0x21BBA0 | `SuspensionBridge_ProcessOccluderFades` |
| 0x218E90 | `SuspensionBridge_RecordFighterBoneHistory` |
| 0x221D30 | `SuspensionBridge_InitAnimals` |
| 0x222080 | `SuspensionBridge_ProcessAnimalAnimation` |
| 0x222F00 | `SuspensionBridge_ProcessAnimalAI` |
| 0x223610 | `SuspensionBridge_ProcessAnimals` |
| 0x21D7C0 | `SuspensionBridge_ProcessDebrisChunks` |
| 0x21CCC0 | `SuspensionBridge_ProcessFallingPiece` |
| 0x21C910 | `SuspensionBridge_ProcessBridgeEndFallEffects` |
| 0x21C020 | `SuspensionBridge_SpawnFallDebris` |
| 0x2199F0 | `SuspensionBridge_ProcessCutsceneObject` |
| 0x2209B0 | `SuspensionBridge_DrawLights` |
| 0x21AFD0 | `SuspensionBridge_SyncNetState` |
| 0x219A70 | `SuspensionBridge_ProcessAmbientSE` |
| 0x21F220 | `SuspensionBridge_ProcessBridgeEndCamera` |
| 0x21E190 | `SuspensionBridge_ProcessWaterSplashes` |

Added by the port (2026-12-09), plates ending "doa3-recomp: recomp/suspbridge.c":

| Address | Name |
|---|---|
| 0x13D830 | `ClearBridgeFighterLoads` |
| 0x13D870 | `AdvanceBridgeSwingPhase` |
| 0x13D940 | `ResetBridgeSpring` |
| 0x13D9B0 | `EvaluateBridgePiecewiseQuartic` |
| 0x13DB00 | `WriteBridgeGround` |
| 0x13DCA0 | `WeighFighterOnBridgeDeck` |
| 0x13DED0 | `ComputeBridgeLoadSegments` |
| 0x13DFD0 | `ComputeBridgeSagCurve` |
| 0x13E170 | `StepBridgeSpring` |
| 0x13E3C0 | `ComputeBridgeTwistCurve` |
| 0x13E520 | `CopyBridgeRopeVertices` |
| 0x13E660 | `ApplyBridgeRopeHeights` |
| 0x13E760 | `CreateBridgeState` |
| 0x13EAE0 | `StepBridgePhysics` |
| 0x13EB70 | `ProcessBridgeFrame` |
| 0x13EC00 | `BuildBridgePlankMatrices` |
| 0x13EDB0 | `RebuildBridgeStateSlot` |
| 0x13EE40 | `ResetBridgeStateAndGround` |
| 0x13EEA0 | `FillPlankMatrixPalette` |
| 0x107030 | `PlaceSuspensionBridgeEndFaller` |
| 0x217450 | `SuspensionBridge_IsFallCameraActive` |
| 0x217DA0 | `SuspensionBridge_BuildPlankObjectTable` |
| 0x2174C0 | `SuspensionBridge_DrawFadedPairLists` |
| 0x21BE50 | `SuspensionBridge_DrawFadedObjectLists` |
| 0x219A70 | `SuspensionBridge_ApplyFighterLights` (was `_ProcessAmbientSE`: it loads FighterLightDescs) |
| 0x219120 | `SuspensionBridge_DrawDebrisChunks` |
| 0x219580 | `SuspensionBridge_DrawLeaves` |
| 0x219440 | `SuspensionBridge_SpawnAmbientLeaf` |
| 0x2197F0 | `SuspensionBridge_ResetLeaves` |
| 0x21EC00 | `SuspensionBridge_ProcessSwingingObjects` |
| 0x21ED80 | `SuspensionBridge_DrawSwingingObjects` |
| 0x218480 | `SuspensionBridge_DrawBridgeEndFallPieces` |
| 0x21F020 | `SuspensionBridge_ProcessLeafTriggerBoxes` |
| 0x21D710 | `SuspensionBridge_RecordFighterPositions` |

Globals added: 0x6E26DC `g_flBridgeConfig` float[10], 0x6E270C `g_anBridgeSwingConfig`
int[6], 0x6E2728 `g_abBridgeFighterWeights` byte[32], 0x6E2748 `g_flBridgeSpringConstants`
float[3], 0xE0D580 `g_abBridgeFighterLoads` byte[128], 0xE0D614 `g_dwBridgeFirstLoad`,
0xE3B180 `g_awSuspensionBridgePlankObjects` ushort[60], 0x77BBD0 `g_abSuspensionBridgeFades`
byte[272].

Found wrong: DOA2.xbe 0x104090 (DOA2U's FUN_00104090, the ledge-fall reaction) carries a DOA3
plate ("Writes DOA3 stage state into the replay frame...") that belongs to Default.xbe's
0x104090; left for its owner.

**Globals typed and named**, with plates:

| Address | Type | Name |
|---|---|---|
| 0x77D228 | float[36] | `g_flSuspensionBridgeRiverbankLandingPoints` |
| 0x77D2B8 | float[36] | `g_flSuspensionBridgeLedgeLandingPoints` |
| 0x77E0B0 | float[32] | `g_flSuspensionBridgeAnimalSpawnPoints` |
| 0x77BA30 | float[8] | `g_flSuspensionBridgeWallEventPoints` |
| 0x440DF8 | float[12] | `g_flSuspensionBridgeLedgeFallEdges` |
| 0xE3BA21 | byte | `g_bSuspensionBridgeIntroPhase` |

**Not changed:**

* `SuspensionBridge_Init` / `_UpdateAndDraw` / `_Lifecycle` / `_OnPropImpact` /
  `_GetPropCollider` and `StageSurfaceSE_SuspensionBridge`: they were already named, and the
  callbacks already had plates.
* All shared functions.

Saved with `/save_all_programs`.

## 12. Port state (suspbridge.c, 2026-12-09)

By the rows of the UpdateAndDraw table (section 5). "Done" means written and compiled, not
seen in a fight.

| # | Item | State |
|---|---|---|
| 1 | intro phase 0xE3BA21 | kept 0 (DOA3 has no SB cutscenes; the Stage Select flyby's phase 2 is not reproduced) |
| 2 | reset on work +0x87 | done for what is ported (`stage_init` on `d2s_take_reset` / a new xpr: fades, cylinders, bridge, flare, dust, render flags 0x109 / 0xB9 / 0x114) |
| 3 | SyncNetState | off (online off) |
| 4, 5 | position ring, bone history | not ported: they feed only the animals |
| 6 | stage matrix, saved lights | done |
| 7 | lens flare 0x77B808 / 0x77B858 | done (`d2s_fx_flare_*`, drawn in `sb_late` = slot 5) |
| 8 | impact event 0x21BAC0 | SE 0x205 at the fighter done (props and wall events); the leaf burst it spawns is not (see 13, 21) |
| 9 | lists 0x77B7A0 / 0x77B7CC | done |
| 10 | cylinders 0x77BA50, occluder fades 0x21BBA0 | done (DOA3's fighter states are not checked while the fall camera runs) |
| 11 | ground dust, lower areas | done (`d2s_fx_emit_*`, objects 0x10A-0x10C) |
| 12 | 0x21BE50, 0x2174C0 | done |
| 13 | leaf trigger boxes 0x21F020 (debris, leaf burst, SE 0x1F6 / 0x1F7) | not ported |
| 14 | DrawBridgeObjects 0x217590 | done: E1 instances, the posts by object set (area, fall camera, previous area), the rope ends instanced at the posts' matrices (FUN_00287F10 is an instanced draw, not skinning), the lamps by TID |
| 15, 16 | debris chunks 0x21D7C0 / 0x218960 / slot 1 0x219120 | not ported |
| 17 | bridge planks 0x217F00 + physics 0x13D760-0x13EEA0 | done: loads, swing, sag, spring, twist, the ground rewrite (also from `sb_height` before the first draw of a load), 60 plank matrices, rope vertex heights (objects 0xA4 / 0xA5 from 0xA4's copy), static bridge 0xA2 in lower areas |
| 18 | bridge-end fall effects 0x21C910 / 0x21C020 / 0x21CCC0 | not ported (they follow T5-T8's placement, which the core does not call) |
| 19 | 0x218480 (bridge-end pieces) | not ported (as 18) |
| 20 | opaque lists 0x77B76C / 0x77B790, objects 0xB5 / 0xB7 / 0xB6 | done; swinging objects 0x21EC00 / 0x21ED80 not ported |
| 21 | bridge-end camera 0x21F220, animals 0x223610 | not ported |
| 22 | water splashes 0x21E190 family (SE 0x1EC) | not ported |
| 23 | stage SE 0x21B1F0 | bridge impact 0x1F5 (on DOA3's ground slam: DOA2U keys it to the camera shake starting), the jump after a fall from the bridge 0x202 (the other fighter entering JUMPING), reset stops by the core; the area 2 / 3 SEs keyed to DOA2U move / animation ids (0x1FF, 0x245, 0x22BC-0x22C1) not ported: those ids are not DOA3's |
| 24 | slots: 0 ropes (+ saved lights), 1 debris, 3 leaves, 5 flare + cutscene object | ropes drawn with the scene (opaque); flare in `sb_late`; debris / leaves not ported; the cutscene-0x71 object track: cutscene only |
| 25 | fighter lights 0x219A70 | done (`sb_fighter_lights`, 20-dword rows made 22-dword descs) |

Gameplay (section 4):

* `next_area` = 0x1441B0's SB case (code immediates 4.5 / -3 / 0); the stage-fall throw test
  FUN_001020D0 reads **DOA3's** table 0x2D3CD8 (same layout, DOA3's move ids).
* `landing` = 0x21F4F0 (tables 0x77D228 / 0x77D2B8, the throw x 2.5 / -2 / -3 immediates).
* fall damage T1 / T4 0x32, T5-T8 0x1E; T2 a stair (`stair_tids`); fall edges area 1
  (0x440DF8, 3); `fall_shots` 1; no jump anchors.
* Approximations: the bridge's MountState is "on the deck" (y within 0.1 of the bridge's own
  curve; DOA3 has no MountState); HIGH_JUMP is DOA3's JUMPING; ThrowStageCollision is taken as
  clear; the fighter weight table 0x6E2728 is indexed by DOA3's character byte (Player +1),
  which may not be DOA2U's FighterId for every character. The ground outside the beam's x
  range uses the end values (DOA2U reads past its arrays there).

Left out, cutscene only: the intro phases (cutscenes 0x7E / 0x96), the cutscene-0x71 object
track (slot 5, dat section 6), the cutscene-0x90 wobble, area 4 (T9).

Left out, not cutscene only (to do): debris chunks; leaf bursts / ambient leaves / leaf
trigger boxes (SE 0x1F6 / 0x1F7); water splashes (SE 0x1EC); swinging objects; animals; the
bridge-end fall effects and camera; the area 2 / 3 move-keyed SEs; T3 (the slope's
stage-fall throws, HandleStageFallThrowMoves 0x10EBE0).

## 13. Core changes needed

Each is outside suspbridge.c; nothing here was changed in the core.

1. **Wire `D2STiers.place`** (d2s_tiers.c). After the switch, before the landing prediction:
   in `d2s_tiers_floor` (or the 0xA8510 path after SetupFloorAndWalls), when the switch's
   TID is 5-8 and the faller is not THROWING / HOLDING, call `s_t[s]->place(tid)`; when it
   returns 1, skip DOA3's re-base for the faller and do not run 0xA1F00's prediction for
   it. DOA2U also starts the ledge-fall reaction FUN_00104090(f, 2) (row 2 of 0x6A81F8:
   moves 0x23F / 0x241 / 0x242 / 0x240 by facing) and sets NoMove; DOA3's counterpart
   (StartMove 0xADE30 with DOA3's move ids) needs a mapping the core owns. Note: FUN_00107030
   writes y 1.3 / 1.4, which fits the bridge, not area 1 / 3: check against 0x108200's order
   before wiring.
2. **The other fighter's jump from the bridge** (recomp_manual.c 0xA2AF0 / 0xA6F80): DOA2U
   (0x1027B0 / 0xF39E0) uses move 0x37 when PreviousTransitionID is 0, else 0x33, with
   vertical speed -20. 0xA2AF0 special-cases only Koku An; SB needs the same path, or
   `D2STiers` fields for the jump move / speed.
3. **T3, the slope** (area 2 -> 3): reached only by DOA2U's stage-fall throws on floors
   6 / 7 (HandleStageFallThrowMoves 0x10EBE0 with IsStairTransition, both fighters on 6 / 7).
   DOA3's stage-fall throws (0xA96A0) have no floor-6 / 7 case; a core hook reading
   `doa2u_stage_floor_type` is needed (shared with Dragon Hill's stairs).
4. **A wall event on DOA3's splat for the lower areas** works through `GuestStage.event`
   (wired); the leaf burst it should spawn needs the leaf system (section 12, not core).
5. **Sound**: `SE_RECS` >= 39, `SE_EMS` >= 38, view-space emitters 965 / 966, a bank over
   0x36000 (section 6), if not already raised.
6. **Guide fix**: STAGE_IMPORT_GUIDE / this doc called FUN_00287F10 a skinned draw; it draws
   one object at each of N matrices (instanced). No skinning support is needed for SB.
7. **Ghidra**: DOA2.xbe 0x104090's plate is DOA3's (see section 11).

## Offscreen buffers and bloom (2026-12-23)

The rule for every stage is STAGE_IMPORT_GUIDE.md section 29. On this stage:

* **Offscreen buffers** (Xbox size x Reflection resolution):
  * None.
* **Bloom**: none in DOA2U.
