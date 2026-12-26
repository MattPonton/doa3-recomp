# Opera (DOA2 Ultimate) as a DOA3 stage: research notes and port spec

Follows [STAGE_IMPORT_GUIDE.md](STAGE_IMPORT_GUIDE.md) and the shape of
[KOKUAN_PORT.md](KOKUAN_PORT.md) (the multi-area model) and
[RAYHOUSE_PORT.md](RAYHOUSE_PORT.md). This is a research-complete port spec; nothing is
implemented yet. The stage-specific DOA2U functions and tables named here are renamed and
commented in the DOA2.xbe Ghidra project (`Opera_*`, `BurningOpera_*`, `g_..Opera..`). The
plate comments end with "doa3-recomp: <plan>". Shared functions were not renamed; what was
learnt about them is in section 10.

DOA2U has two stage ids for the opera house:

* **0x0A Burning Opera**: the opera house on fire. It has fire lights, flame and smoke
  emitters, embers, collapsing scenery and debris.
* **0x0B Opera**: the same building, intact. It has a floor reflection, a glow pass and
  light shafts.

Both have the same four grounds. The fight starts on the raised opera stage (area 0). A
fighter knocked off the front corners lands on the side staircases (area 1). A fighter
knocked off the front centre drops to the floor in front of the stage (area 2). From the
stairs, a further fall or a stage-fall throw down the stairs ends on that same floor
(area 2). Area 3 is not a fighter area. It is a ground used only by Burning Opera's
falling debris.

**DOA3 has no stage at this location.** DOA3's stages (cases of SetupFloorAndWalls 0xDBA40)
include no opera house or theatre. The nearest mechanical model is Lorelei, a multi-tier
stage with StageMode 0-4 and falls between tiers. So both DOA2U ids are new content: they
add a new location, a three-level fall layout and Burning Opera's fire effects.

## Status

**Core (rollback.487, STAGE_IMPORT_GUIDE.md 23): built, but multi-tier work is PAUSED (the user, 2026-12-08), and nothing below is tested in a fight.** Built: up to 9 areas, the real area held host-side (`d2s_area`) while the tier byte stays 0 / 1, the per-area height scale (`g_d2s_hscale` in 0xDBE20 / 0xDBFF0 / 0xDC0E0). DOA2U's 0x21 cliff edges can map to DOA3's 0xE stage-fall-throw edge in the AreaDef; the default is off while paused. Multi-area data goes in `D2STiers` through `d2s_tiers_set` (next area, fall damage, landing, scripted fall shots, jump anchors, fall edges, stairs, immediate switch). Ready too: 0x0B's files from datadvd.afs, 4 areas, and the stairs and immediate switch by data. Not done: area 3's raw section (a copy flag), and the loader for the {0x0A, 0x0B} other-id variant (the ids are stored).

One row group per id. Where a step is shared, the 0x0B row says "as 0x0A".

| Step | 0x0A Burning Opera | 0x0B Opera | Where |
|---|---|---|---|
| 1 Files, T: names, DOA3 id, file row | not started. datahdd 166 / 167 (OH) | not started. **datadvd** 214 / 215 (OH2): the stage importer serves only datahdd.afs today | doa2u_stage.c, d2s.c |
| 2 Ground, walls, floor (converter) | not started. 3 fighter areas plus a debris ground. **The replayer needs XORPS** (area 0) and `xor ecx,ecx; mov [abs],ecx` (area 3). Keep dat sections 3, 4 and 5 | as 0x0A (the grounds are identical). The OH2 dat has no section 5 | doa2u_stage.c |
| 3 Stage Select, art, flyby, reverb, lights, fog | not started. Singles row only (DOA2U entry 9, not in Tag). Reverb rooms 37 / 111. Flyby script 0x34 | not started. No Stage Select row in DOA2U: Time Attack variant only (§2). Rooms 38 / 112 | d2s.c |
| 4 Sound: env bank + SE records | not started. env_OH.wva (datahdd 413) is **555,700 bytes, over 0x36000**. 21 records / 29 emitters: **over SE_RECS 8 / SE_EMS 12** | not started. Same bank, 3 records / 4 emitters | d2s.c (shared limits) |
| 5 Stage code (effect inventory §5) | not started. 50 functions, about 27 KB of UpdateAndDraw tree | not started. 17 functions, about 6.6 KB | new opera.c |
| 6 Props | none: 0x6E3480 -> 0x752864 = {ReturnZero, ReturnZero, ReturnZero, ReturnTrue} | none (same struct) | |
| 7 Wall breaks | none. Wall splats trigger scenery responses instead (§5, item W) | splat responses as 0x0A, smaller | opera.c |
| 8 Danger zones / falls | not started. 4 transitions (§4); stair falls and stair throws are **not in DOA3** | as 0x0A | opera.c, kokuan-style tier switch |
| 9 Replays | not started. 7 bytes of stage state per DOA2U frame; tier change mid-replay | as 0x0A | opera.c, d2s.c |
| 10 Online | off (as the other imported stages) | off | |

## 1. Identity

| | 0x0A Burning Opera | 0x0B Opera |
|---|---|---|
| STAGE_ID | `STAGE_ID_BURNING_OPERA` 0x0A | `STAGE_ID_OPERA` 0x0B |
| Callbacks (0x6E2F78 + id * 0xC) | 0x752630: `BurningOpera_Init` 0x1F87D0, `BurningOpera_UpdateAndDraw` 0x1F8990, `BurningOpera_Lifecycle` 0x1F88A0 | 0x7599D0: `Opera_Init` 0x1FB8C0, `Opera_UpdateAndDraw` 0x1FBA80, `Opera_Lifecycle` 0x1FBA30 |
| Code | 0x1F03E0-0x1F8AFF. Init tree 16 functions / 3,679 B; UpdateAndDraw tree 50 functions / 26,869 B | 0x1F8B00-0x1FBB1F. 17 functions / 6,590 B (Init 5 functions / 1,579 B) |
| StageFileIDs 0x693C30 | 704 / 705: datahdd.afs 166 `stage_OH.xpr` 6,240,256 B, 167 `sOH_dat.bin` 137,460 B | 777 / 778: **datadvd.afs** 214 `stage_OH2.xpr` 6,219,776 B, 215 `sOH2_dat.bin` 102,508 B |
| Env bank (0x693D90 + id * 2) | 0x56B = datahdd 413 `env_OH.wva`, 555,700 B | same bank |
| SE row 0x7AD248 | {3, 4, 4}: records 66-86 (21), emitters 89-117 (29), waves 0x4000-0x4010 | {3, 5, 5}: records 87-89 (3), emitters 118-121 (4), waves 0x4002, 0x4008-0x400A |
| Reverb (0x6E3128 + id * 8) | room 37, slow-motion 111 | room 38, slow-motion 112 |
| Slow-motion room by area | GetStageSlowMotionReverbRoom 0x14A140 has no Opera case: the row's room for every area | same |
| Area reverb | none: no reverb call in the Opera code | none |
| Companion stage (0x695978) | 0xFF: no linked stage id, all areas in one slot | 0xFF |
| TransitionDefinitions 0x6A7E98 (12-byte rows) | type 2, no extra-info table, offset 0: the area changes in place (FUN_00102DC0 only re-runs InitStageCollisionData / SetupSubStage) | type 2, same |
| Props (0x6E3480) | 0x752864: count ReturnZero, so no props | same struct |
| Footsteps | table 0x697A40 -> 0x697970. Surface function (FUN_0014AF60) returns 0 (ReturnZero) | same |
| Body falls | 0x697B50 -> 0x697AB0 (the common rows) | same |
| Flyby | 0x63FC90 + id * 8 -> list 0x63FC48: 1 script, id 0x34 | same |
| Fog (0x6C9318 + id * 0x20) | mode 3, colour (110, 80, 60), start -5, end 100: a smoky orange | mode 3, colour (200, 190, 140), start 0, end 170 |
| Light row (0x6C9BF8 + id * 0x140) | ambient (0.25, 0.24, 0.23), key (1.1, 0.9, 0.85) | ambient (0.3, 0.3, 0.25), key (1.1, 1.0, 0.85) |
| Fall damage (FUN_00101EC0) | 20 (0x14), or **30 when TransitionID == 3** (the centre drop) | same |

The Stage Select art: name sprite 0x50043, preview 0x50016 (DOA2U entry 9). 0x0B has no
art of its own in the select table.

## 2. Reachability

| Path | 0x0A | 0x0B |
|---|---|---|
| Stage Select table 0x6E22A4 (22 entries of 0x18) | entry 9 (ids 0A 0A 0A), in spans {0,16} and {0,21}, **not** in the Tag / Team span {16,5}: singles only | no row |
| Singles Random pool 0x692BD0 (21 stages) | yes | no |
| Tag Random pool 0x692BC8 {09 37 38 33 36} | no | no |
| Story fixed fights (StoryModeDefs 0x692658, 0x54 per story, 7 fights of 12 bytes: StageID +6, StageTransitionID +7) | Helena (story 7) fight 6, Lei Fang (10) fight 4, Ayane (11) fight 3; all TransitionID 0 | none |
| Story random fills (pool 0x692BA4, 20 stages, RandomizeStageList 0xC4610) | yes | no |
| Stage variant groups 0x693370 ({ptr, count} x3, found by FUN_000C47E0) | group {0A 0B} | group {0A 0B} |
| Time Attack single (InitializeGameMode 0xCCED0, mode 4 with 0x87D49D == 0 -> FUN_000CA010 -> FUN_000C7FD0(0x692BA4, 8)) | picked from pool 0x692BA4, then replaced by a random member of its group | **the only way to reach 0x0B**: 50/50 with 0x0A |
| Tag Battle (mode 7, 0xC7410, RandomTagStages), Team | no | no |
| Survival | no (always Danger Zone) | no |
| Menu stage scroll (StageScrollTask 0x69F00, list 0x670AE8 {stage, SubStageID, flag} x22) | entry 21 = {0x0A, 0, 0} | no |
| Battle Record random (GetRandomStageBattleRecord) | not checked | not checked |
| Areas reached only by falling | areas 1 and 2 (Story always starts at TransitionID 0) | same |

In Story the variant group only marks the other members as used. Every fight starts in
area 0: FUN_000C7F00 sets TransitionID to 0 (or to the Story fight's StageTransitionID,
always 0 for Opera) and calls SetupSubStage.

**DOA3 plan.**

* **Two DOA3 ids**, one per DOA2U id. Take free ids from 0x59-0x5D, as the coordinator
  assigns them.
* **0x0A** gets a singles Stage Select row and joins the DOA3 singles random pool. It
  also joins the Story / Time Attack pool once 0x303488 is relocated
  (STAGE_SELECTION_AND_REPLAY.md §3).
* **0x0B** goes in, in order of preference:
  * the Stage Select variant of 0x0A's position, if the 16-byte variant array is
    relocated (STAGE_SELECTION_AND_REPLAY.md §1.2: this is also the blocker for a third
    singles stage);
  * or only DOA2U's Time Attack swap: a host hook after DOA3's BuildRandomStageList
    0x7E430 that replaces 0x0A with 0x0B half the time.
* Neither id goes in the Tag lists.

## 3. Ground (dat and LNK)

SetupFloorAndWalls 0x143B10 maps both ids by SubStageID, and each setup reads its own dat
section:

| Sub | Setup | Section |
|---|---|---|
| 0 | 0x13F4F0 | 0 |
| 1 | 0x13F5D0 | 1 |
| 2 | 0x13F6B0 | 2 |
| 3 | 0x13F790 | 3 |

Each setup is 0xE0 bytes. The four grounds of OH and OH2 are byte-identical.

| Area | What it is | Grid | Floors | Walls |
|---|---|---|---|---|
| 0 | the raised opera stage | cell 0.3, refY 0 (**written by XORPS**), x -21..21, z -18.9..25.5, 140 x 149 | 0: 3,570 cells, x -9.6..9.3, z -5.7..11.7, height 1.0-1.36. 15: 17,290 (outside) | 51 walls: <ul><li>0x12 x12: back corners, some 0 tall;</li><li>0x16 x1: the front edge, z -5.91, x ±6.01, at floor level;</li><li>0x21 x2: the front diagonal corners, (±6.01, -5.91) to (±9.65, -3.48), at floor level;</li><li>0x1F x29: the sides at x ±9.7 (rail openings 0.9-1.07 between pillars 5.8 tall) and the back at z 12.02 (1.10-1.20);</li><li>0xFE x7</li></ul> |
| 1 | the two side staircases (\|x\| 7.4-11) down from the stage, joined at the bottom by a band of the lower floor | cell 0.5, refY -2.825, x -16.5..17, z -21..3.5, 68 x 50 | 0: 801 (stairs, height 1.13 down to -1.83, z -12.5..3.5). 6: 23 (strip z -13.5..-13, height -1.80). 7: 550 (band z -21..-14, height -1.8). 15: 2,026 | 23 walls: 0x10 x21 (no splat, 0-2.83 tall: the stair sides and the stage outline), 0xFE x2 |
| 2 | the floor in front of the stage | cell 0.5, refY -3.7, x -25..25, z -34..7.5, 101 x 84 | 0: 876, x -11..10.5, z -19..-6.5, height -2.70..-1.80. 15: 7,608 | 25 walls: <ul><li>0x17 x7: the stage's front face (4.16) and the stair sides (3.13 down to 0.16);</li><li>0x1A x8: the front barrier, about 1.09;</li><li>0x1F x4: about 1.09;</li><li>0x10 x2: the stair foot, 0-0.43;</li><li>0xFE x4</li></ul> |
| 3 | debris collision only | cell 0.5, refY -3.7, x -25..25, z -34..25.5, 101 x 120 | 0: 10,030. 15: 2,090 | 0 (written as `XOR ECX,ECX; MOV [0xE0D65C],ECX`) |

All areas share one world frame (transition type 2 moves nobody). Area 2's floor 0 is the
same place as area 1's floor 7 band.

**Dat sections.** OH has 6 sections: 0x20, 0xA72C, 0xC394, 0x107E8, 0x166B0, 0x1906C. OH2
has 5 (it has no section 5).

* **Section 4** (dat+0x10, 10,684 B, begins "PVX\0"): the occluder shapes for the camera
  fades. `*_ProcessOcclusionFades` reads it at +0x14 + idx * 4, with the centre at +0x10
  and the radius at +0x1C.
* **Section 5** (OH only, dat+0x14, 34,964 B): animation curves {x, y, z, rot x, y, z} per
  frame for the animated objects (FUN_001F20D0).
* The converter must keep sections 3, 4 and 5 as they are.

**Proposed k_stage entries** (the AreaDef layout is Koku An's; each id is a StageDef of its
own, with 3 fighter areas):

```
area 0: { 0x13F4F0, 0xE0, 0, 0, 0, { {0x12,10}, {0x16,0x0E}, {0x21,0x0E}, {0x1F,CUT}, END }, { {15,8}, END } }
area 1: { 0x13F5D0, 0xE0, 0, 1, 0, { {0x10,8}, END },                                    { {6,6}, {7,6}, {15,8}, END } }
area 2: { 0x13F6B0, 0xE0, 0, 2, 0, { {0x10,8}, {0x17,CUT}, {0x1A,0x14}, {0x1F,CUT}, END }, { {15,8}, END } }
out (OH):  6, { -1, -2, -3, 3, 4, 5 }     out (OH2): 5, { -1, -2, -3, 3, 4 }
```

| DOA2U | DOA3 | Why |
|---|---|---|
| wall 0x12 | 10 | full splat |
| walls 0x16, 0x21 | 0xE | Both give WallSplatState 3 (pass through) in ClassifyWallSplatOnWallHit 0x103E30, and IsWallSkippedByQuery2 0x33BC0 skips both. DOA3 0xA8EC0 passes only 0xE |
| wall 0x1F | CUT at 1.2 | Rails 0.9-1.07 become 0x14 (low); pillars 5.8 become 10. **The back wall is 1.10-1.20, right at the threshold**: check the exact float against DOA2U's IsLowWallSplat 0x1062E0 (< 1.2 is low) |
| wall 0x10 | 8 | no splat (DOA3 IsFullWallSplatType 0xAB240 makes 0x10 / 0x11 low except on 0x33) |
| wall 0x17 | CUT | height-checked in DOA2U |
| wall 0x1A | 0x14 | always low |
| wall 0xFE | 0xFE | outer bound |
| floor 0 | 0 | ground |
| floor 15 | 8 | DOA3's danger floor (>= 8), read by DetectStageFall 0xA77B0 |
| floors 6 / 7 (area 1) | 6 | DOA2U slips on 6, and DOA3's 7 is not a plain floor. opera.c reads DOA2U's 6/7 from the original dat (section 1) for the stair-fall landing test (§4) |

Area 3 is not converted into a DOA3 ground. opera.c samples its height grid straight from
the raw section 3, in place of FUN_00144850(3) / FUN_00145240 / FUN_00144890 (§5, item 15).

## 4. Areas and transitions

### 4.1 DOA2U rules

* **GetNextTransitionID 0x1441B0** (a duplicate at 0x144840), Opera case:
  * **From TransitionID 0**, when neither fighter is in a stage-fall throw (FUN_0010BA60,
    the g_awStageFallThrowMoves lookup): x < -6 gives 1, x > 6 gives 2, else 3.
  * **From TransitionID 0**, when one of them is in a stage-fall throw: x >= 0 gives 2,
    else 1.
  * **From 1 or 2**: 4.
  * **From 3 or more**: unchanged.
* **SetupSubStage 0x144660**:

  | TransitionID | Area (SubStageID) |
  |---|---|
  | 0 | 0 |
  | 1 / 2 | 1 |
  | 3 / 4 | 2 |
  | 5 or more | unchanged |

* **What drops a fighter:**

  | From | Through | To | TransitionID |
  |---|---|---|---|
  | area 0 | the 0x16 front edge (x ±6) | area 2 | 3 |
  | area 0 | the 0x21 corners (\|x\| 6-9.65) | the staircase on that side, area 1 | 1 / 2 |
  | area 1 | floor 15 past the open edges of the stairs | area 2 | 4 |
  | area 1 | a stage-fall throw down the stairs | area 2 | 4 |

  * The fall itself is DetectStageFall 0x107FD0. It needs all 9 skeleton probes over
    floor 15 while the fighter is passing through (state 3) or FALLING.
  * Opera is in none of the over-the-wall groups (IsStageFallOverWallAllowed 0x101B80,
    CheckSecondaryFallOverStage 0x101C00, FUN_00101C70, FUN_00101B10). So no wall gives
    the state-4 fall, and the 0x1F side rails give a low splat only.
* **Stair transitions.** IsStairTransition 0x101D60 is true for Opera's TransitionIDs 1
  and 2. In UpdateWallAndFallingInteractions 0x108200, case 0/1:
  * **In a stair transition**, the switch (FUN_00102DC0) happens **as soon as the fall is
    reported**, without waiting for the landing. Each fighter more than 1.0 above the new
    ground then gets BeginAirborneStageFall.
  * **Otherwise (from area 0)**, the switch waits until the faller's physics y is down to
    the ground plus the drop offset (0). The stair-throw table 0x6A8210 (7 rows) lets a
    throw pair through either way.
* **Stage-fall throws (HandleStageFallThrowMoves 0x10EBE0).** The rows are
  g_awStageFallThrowMoves (14 u16 per row: +0 fighter, +2 throw, +3 fall, +4 landing,
  +5 second landing, float at +20 the probe distance).
  1. On the fall move, the ground ahead (downhill) is sampled. On floor 6/7 the move
     becomes the landing move.
  2. On the landing move, in a stair transition with both fighters on floor 6/7,
     FUN_00102DC0 switches to transition 4.
  3. The second landing move (FUN_00101E80) is White Storm upper only, so not Opera.

  Area 1's floor 6/7 band (z < -13, the bottom of the stairs) is that landing edge.
* **Transition data.** TransitionDefinitions row: type 2 for both ids. GetTransitionData
  0x100E50 returns 2, and FUN_00102DC0 moves nobody: InitStageCollisionData,
  SetupSubStage, done.
* **Camera.** The scripted shots table 0x64A560 has 20-byte rows {script, keyframes,
  stage, TransitionID, group}. Opera has a single shot, **0x649D20, for TransitionID 3
  only** (the centre drop), for both ids, in groups 4 and 0x11:
  * one keyframe, field of view 35.5;
  * eye offset (-1.96, 0.86, -3.79) from the landing;
  * the end field 4 (Koku An's shots use 5).

  The stair transitions 1, 2 and 4 have no scripted shot, so the normal battle camera
  follows them.
* **The other fighter.** GetStageTransitionAnchor 0x14B010 has no Opera case, so the jump
  0x1027B0 uses the default start.
* **Damage.** FUN_00101EC0 (from GetDamageToApply 0x10CFB6 and ApplyDamageToFighters
  0x115B31) gives 20, or 30 when TransitionID == 3.
* **Round carryover.** TransitionID is set only at fight start (FUN_000C7F00), so later
  rounds start in the area where the last fall ended, as on Koku An.
* **Replay of a fall.** DOA2U replays the recorded frames, and SubStageID follows the
  recorded TransitionID.
* **Wall splats.** StartWallSplatReactions 0x107550 has an `STAGE_ID_OPERA` case: row 1
  and 0xDF3C60 set, beside Suspension Bridge's. It sits in the state-4 /
  IsStageFallOverWallAllowed branch, which Opera never reaches, so it is dead code. Wall
  splats also fire the stage event FUN_0014A380, which runs
  `BurningOpera_HandleWallSplatEvent` / `Opera_HandleWallSplatEvent` (§5, item W).

### 4.2 DOA3 mapping (rule: same mechanism, feed it DOA2U's data)

| DOA2U | DOA3 | Port |
|---|---|---|
| Pass-through 0x16 / 0x21 (state 3), 0x103E30 | 0xA8EC0 type 0xE | converter: 0x16 / 0x21 become 0xE |
| DetectStageFall 0x107FD0 over floor 15 | DetectStageFall 0xA77B0 over floor >= 8 (Player +0x51 = 0xF) | DOA3's own: floor 15 becomes 8 |
| GetNextTransitionID 0x1441B0, SetupSubStage 0x144660 | tier picker FUN_000A8370 (TransitionDefinitions 0x21FC58), ApplyStageTierSwitch 0xA8510, tier 0xC59863 / 0xC59862 | Override 0xA8510 as Koku An's `nk_tier_switch`. `op_tier_switch` computes DOA2U's rule (fighter x, stage-fall-throw flag), writes the TransitionID to the tier byte 0xC59863, and calls `d2s_set_area` with {0,1,1,2,2}[tier]. Add 0x0A / 0x0B to `area_follows_tier` with that map |
| Stair transition: switch at once, BeginAirborneStageFall above 1.0 | **absent**: ProcessStageTransition 0xA72A0 calls only 0xA77B0 and 0xA7990, and always waits for the landing | Host: on Opera tier 1 / 2, call the switch as soon as 0x9B243E reports a faller, then DOA3's BeginAirborneStageFall 0xA92C0 for a fighter more than 1.0 above the new ground |
| HandleStageFallThrowMoves 0x10EBE0 (floor 6/7 landing, both on 6/7 -> transition 4) | **absent** (DOA3 keeps only the requirement check CheckStageFallThrowRequirement 0xA96A0, table 0x2D3D68) | Host port in opera.c. Per frame, for THROWING / HOLDING fighters, match DOA2U's rows (mapped to DOA3's move ids). Sample the raw area-1 floor (6/7) ahead, set the landing move, then switch to tier 4. Verify the rows have DOA3 twins (0xA96A0's table) |
| Over-the-wall falls (state 4) | 0xABAE0 / 0xABB40 | not used: Opera is in no group |
| StartWallSplatReactions 0x107550 (Opera case is dead) | 0xA7990 | DOA3's default (row 2); nothing to add |
| IsLowWallSplat 0x1062E0 (height) | IsFullWallSplatType 0xAB240 (type) | converter CUT at 1.2 (see the 0x1F back wall) |
| Fall camera: 0x64A560 shot 0x649D20 for TransitionID 3 | state 6 at the tier change (0x21DD0) | Generalise Koku An's `nk_fall_camera` to read 0x64A560 by DOA2U id and TransitionID. Only tier 3 has a shot; on 1 / 2 / 4 leave DOA3's own state 6 or the normal camera (hand test) |
| The other fighter's jump 0x1027B0 / InitStageTransitionJump 0xF39E0 | 0xA6F80 / 0xA2AF0, prediction 0xA1F00 | DOA3's own, default anchors (DOA2U has no Opera anchor) |
| Fall damage FUN_00101EC0: 20 / 30 | GetFallDamageForPlayer 0xA68C0: default 0x14 | 20 is the default. **30 on tier 3 needs a case**: a gen hand edit or a host override of 0xA68C0 for the two ids |
| Move boundaries 0x105380 branch 4 | 0xAA8C0 via `d2s_move_bounds` | `move_bounds_src` cases 0x0A / 0x0B: va 0x440C78 (`g_dwOperaMoveBoundarySet`), count 1, every area. The set is 4 points, (2.5, 12) (1.5, 9) (-0.5, 9) (-2.5, 12), wall type 0x11: the back centre of the stage. DOA2U applies it only when GetBoundaryMoveRequirementMatch == 1 exactly |
| Round carryover | the tier byte persists (ResetTierForRound 0x76DD0 resets only two-slot pairs) | as Koku An |
| Tier partner | 0x2FF818 read out of range for ids >= 0x4E | needs the relocation (STAGE_SELECTION_AND_REPLAY.md §6.2), as for every imported stage |

### 4.3 Interaction survey (for hand tests)

| Case | DOA2U | Expected in DOA3 |
|---|---|---|
| Hit off the front centre (\|x\| < 6) | pass through 0x16, fall to area 2 (tier 3), shot 0x649D20, 30 damage | same |
| Hit off a front corner (\|x\| > 6) | pass through 0x21, fall onto the stairs (tier 1 / 2), 20 damage | same |
| Hit into a side rail (0x1F, about 1.0) | low splat, no fall | 0x14 low splat |
| Hit into a side pillar or a 0x12 back corner | full splat; the Opera event (scenery response) | full splat; host event |
| Knocked off the stairs' open side (floor 15) | immediate switch to area 2 (tier 4) | host stair switch |
| Stage-fall throw at the top of the stairs | thrown pair tumbles down to the 6/7 band, then area 2 | host port |
| Stage-fall throw at the stage front (tier 0, in a fall throw) | x >= 0 gives tier 2, else tier 1 | host `op_tier_switch` |
| Back of the stage (move bounds) | boundary at z 9-12 for matching moves | `d2s_move_bounds` |

## 5. Effect inventory

All effects run off the stage slot's work memory. Both UpdateAndDraws are listed in call
order. "Fight / cutscene" is a first reading of the guards in each function (StageAnimFrozen,
InCutscene, GameState): "fight" where the function bails out of menus / cutscenes, "both"
where no guard was seen. Confirm per function when porting.

### 5.1 Burning Opera (0x0A), `BurningOpera_UpdateAndDraw` 0x1F8990

| # | Effect | DOA2U | Fight / cutscene | Proposed DOA3 mechanism | Status |
|---|---|---|---|---|---|
| 1 | Work matrix +1 y | inline | both | stage draw matrix | not started |
| 2 | Replay / net state unpack, then the stage state step | `BurningOpera_LoadReplayState` 0x1F8920 (Opera_UnpackStateBits from 0x8A7EDC +0x44) -> `BurningOpera_ProcessStageState` 0x1F74D0 = `BurningOpera_DetectFallThrows` 0x1F04F0 + `BurningOpera_SelectCollapseEvent` 0x1F2ED0 | fight | host state block plus the per-frame replay record (§7) | not started |
| 3 | Particle system reset or run (3 systems at 0x757540, 0x30 each, callbacks +0x28 / +0x2C); reset on 0x87 or a frame step > 5 | FUN_001F1D70 | both | opera.c particle module | not started |
| W | **Wall-splat scenery response.** A splat near one of 6 points (0x752800, radius 0x752860) sets the slot index / timer; below y -4 or above 9 it marks 0xE381C8 / 0xE381C0 | `BurningOpera_HandleWallSplatEvent` 0x1F05F0 (from FUN_0014A380); `BurningOpera_SpawnWallSplatParticles` 0x1F1F00 (6 rows of 0x7575D8 call the system spawn callbacks) | fight | Trigger from DOA3's splat (WallSplatState 1 / 4, or 0xA7990's call) with the splat position; same tables read from DOA2.xbe | not started |
| 4 | Stage SEs (looping fire, crackle) | `BurningOpera_ProcessStageSE` 0x1F6F10 (GetStageSERecord / TriggerStageSERecord, state 0xE380E8), resets via FUN_001F2CA0 | both | d2s SE records; **needs SE_RECS >= 21, SE_EMS >= 29** | not started |
| 5 | **Fire light flicker**: the lights and fog (0xE380C4) flicker with Random + FastSin; a fighter draw hook lights the fighters with the fire | `BurningOpera_ProcessFireLights` 0x1F7880 -> `BurningOpera_ApplyFireLightFlicker` 0x1F5680 (SetFighterDrawHook) | both | DOA3 light row and fog per frame (d2s fighter_lights / fog hooks); host RNG | not started |
| 6 | Stage-fall-throw SEs: area 1 record 0x51 at emitters 0x6D / 0x6E at the fighter (Zack / Tina / Jann Lee rows); area 2 record 0x50 at emitter 0x6C at a bone; StopStageSE on reset | `BurningOpera_ProcessFallThrowSE` 0x1F3270 (flags from 0x1F04F0 via FUN_0010BA60 / FUN_0010BB40) | fight | with the host stair-throw port (§4.2) | not started |
| 7 | **Occlusion fades** of 46 scenery objects (alphas 0x75287C) by the camera, from dat section 4 shapes | `BurningOpera_ProcessOcclusionFades` 0x1F33E0 (FUN_0014B400, FUN_001020D0, FindNearestWallForFighter, IsCameraCut, FUN_0014B4D0 / 0x14B5E0) | both | opera.c, per-object alpha on the d2s draw list | not started |
| 8 | Scenery draw list, chosen by camera state (6 / 0x1B) and TransitionID | `BurningOpera_DrawSceneryList` 0x1F0800 (list 0x753420, 0x75267C, matrices 0x7530A0) | both | opera.c draw callback, area from the tier | not started |
| 9 | Unless StageAnimFrozen: dat-section-4 shape responses and splat flags (replay seek 0x8A7ED4), and object set 0x75491C | FUN_001F7630, FUN_001F40A0 | fight | opera.c | not started |
| 10 | **Burning banners / flags** (vertex buffer, atan2f) | FUN_001F4420 (FUN_00283070 / FUN_00282FD0) | both | opera.c dynamic VB | not started |
| 11 | Opaque objects pass: 7 objects at 0x75490C with swapped lights (0x754E78) | FUN_001F0950 | both | d2s draw with per-object light | not started |
| 12 | **Fire and smoke emitters**: 5 instances at 0x758FE0-0x7590A0 plus 2 of a second kind at 0x7590D0 / 0x759100 (Random, SinCos; FUN_001F2900 / 2500 / 2590 / 2700 / 27F0) | `BurningOpera_ProcessFireEmitter` 0x1F6330, `BurningOpera_ProcessFireEmitterB` 0x1F6920 | both | opera.c particle pass, frame-step driven, host RNG | not started |
| 13 | **Collapse events.** Area 2 only, not in win poses. Every 32 frames each of 6 zones (0x7526B8, 0x38 each) counts while the fighters' midpoint is inside and the camera faces it; past 0x7527F8 frames, Random <= 0x7527FC starts an unused event: index `g_dwBurningOperaEventIndex` 0xE381F8, timeline `g_dwBurningOperaEventFrame` 0xE381FC 1..255, used flags 0xE381E0[i] | `BurningOpera_SelectCollapseEvent` 0x1F2ED0 | fight | opera.c; event state in the replay record | not started |
| 14 | Collapse cues: SE records at transformed points (0x757EDC, 0x3C rows) and **StartCameraShakeEvent** (0x757EE4) on the event's frames; two splat cues (0x7576BC); stops SEs 0x6F-0x75, 0x55-0x56 on reset | `BurningOpera_PlayCollapseEventCues` 0x1F6130 | fight | d2s SE plus DOA3's camera shake | not started |
| 15 | **Falling debris and sparks**: particle systems 0 / 1 (0x757540, 0x757570) and debris system 2 (0x7575A0) that bounces on **area 3** (FUN_00144850(3) / FUN_00145240 / FUN_00144890 swap SubStageID) | `BurningOpera_ProcessParticleSystem` 0x1F7900 x2, `BurningOpera_ProcessDebrisSystem` 0x1F7ED0, FUN_001F5F30 | fight | opera.c; area 3 sampled from the raw dat section 3 (no SubStageID swap). Negative frame steps run backwards (DOA2U's replay rewind) | not started |
| 16 | **Animated collapsing scenery** driven by dat section 5 curves (object +0x108) | `BurningOpera_DrawAnimatedObjects` 0x1F22F0, FUN_001F20D0 | fight | opera.c; keep section 5 | not started |
| 17 | **Embers / sparks** vertex buffers; one set follows the camera jump and SampleHeight | FUN_001F4A20 (0x755338, 0x755438), FUN_001F53C0 (FUN_001F1460 / 1130 / 1290 / 10A0) | both | opera.c | not started |
| 18 | Stage lights | LoadActiveLights(0xE37F40), ApplyActiveLight 0-3, CommitLights | both | d2s light rows | not started |
| 19 | Extra effects: 0 none; 3 `FUN_001F88F0` (faded pass FUN_001F0C40, FUN_001F3A90, FUN_001F59A0, FUN_001F2080, FUN_001F5030); 5 `FUN_001F74C0` (additive pass FUN_001F2DD0, **heat / post effect** FUN_001F45E0 with the pixel shader at 0xE38210, cutscene 0x3E aware) | SetExtraEffectFunc | both | d2s late-draw hooks; the post effect as a DOA3 post pass or skipped (needs a shader port) | not started |
| 20 | State pack into ReplayDataPtr +0x44 (7 bytes) and the net packet | `BurningOpera_StoreReplayState` 0x1F2E60 -> Opera_PackStateBits 0x1F03E0 | fight | per-frame host record (§7) | not started |

**Init** `BurningOpera_Init` 0x1F87D0:

* SaveWorkFogParams;
* FUN_001188A0(0xE37F40) (lights);
* the 65 fade alphas set to 1;
* FUN_001F0FA0: a 0x200 x 0x100 render target object 0x27AED0, Random params 0x755144,
  cutscene 0x3E flag 0x7550A8;
* FUN_001F4830;
* FUN_001F0770 (render flags);
* FUN_001F1750 (random phases of the 0x755710 objects);
* FUN_001F1D20 and FUN_001F2CA0 (resets);
* FUN_001F7560.

**Lifecycle** `BurningOpera_Lifecycle` 0x1F88A0:

* `BurningOpera_CreateWorkBuffers` 0x1F7440 uses StageDataAddresses[slot][0] + 0x24000,
  [1] + 0x680000 and [2]. opera.c must allocate its own.
* Phase 2 deletes the pixel shader at 0xE38210[slot].

### 5.2 Opera (0x0B), `Opera_UpdateAndDraw` 0x1FBA80

| # | Effect | DOA2U | Proposed DOA3 mechanism | Status |
|---|---|---|---|---|
| 1 | Replay / net state unpack | `Opera_LoadReplayState` 0x1FB530 | host record | not started |
| 2 | Stage-fall-throw SEs | `Opera_ProcessFallThrowSE` 0x1F97A0 (flags `Opera_DetectFallThrows` 0x1F8BF0) | with the stair-throw port | not started |
| 3 | Occlusion fades | `Opera_ProcessOcclusionFades` 0x1F9910 | as 0x0A | not started |
| 4 | Scenery draw list | `Opera_DrawSceneryList` 0x1F8EE0 | as 0x0A | not started |
| 5 | A camera-facing object (0x75B490) | FUN_001FA100 | opera.c | not started |
| 6 | Unless frozen: shape responses and object set | FUN_001FB670, FUN_001FA5B0 | opera.c | not started |
| 7 | Banners / curtains VB | FUN_001FA930 | opera.c | not started |
| 8 | Opaque objects pass | FUN_001F9050 | d2s draw | not started |
| W | Wall-splat scenery response (6 points at 0x759A10) | `Opera_HandleWallSplatEvent` 0x1F8CF0 | as 0x0A | not started |
| 9 | Extra effect 1: **floor reflection** (ComputeStageMirrorCamera, SetStageMirrorTarget, ApplyFighterLighting, DrawEffectObject) | `Opera_DrawStageReflection` 0x1FAAF0 | **d2s_mirror.c** (the user's rule: DOA2U's method, Reflection resolution honoured) | not started |
| 10 | Extra effect 3: faded pass + FUN_001F9F20 | FUN_001FB4D0 (FUN_001F9340) | d2s late draw | not started |
| 11 | Extra effect 5: cutscene-aware ApplyStageGlow plus light shafts using cutscene frames | `Opera_DrawGlowPass` 0x1FB4E0, `Opera_DrawLightShafts` 0x1FB120 | d2s glow (DOA3 post glow) plus an opera.c shaft pass | not started |
| 12 | State pack | `Opera_StoreReplayState` 0x1F96B0 | host record | not started |

* **Init** `Opera_Init` 0x1FB8C0: StageSlot_InitDownsampleTarget ("OH2: hotblur") and
  SetupStageTiledTarget 0x100 x 0x100 ("refstage", the reflection).
* **Lifecycle** `Opera_Lifecycle` 0x1FBA30:
  * `Opera_CreateRenderResources` 0x1FB450 (FUN_001FA1D0, StageSlot_CreateVertexShader,
    StageSlot_CreatePostFxShaders, FUN_001F9640);
  * phase 4: ClearStageTiles;
  * phase 2: release the post-FX and vertex shaders.

## 6. Sound

* **Bank.** env_OH.wva (datahdd 413, 555,700 B) serves both ids. It is about 2.5 times
  DOA3's stage SE bank buffer (0x36000 at 0x946320 / 0x97C320). Needs the shared bank
  enlargement (as Ray House, Miyama).
* **SE records.**
  * Burning Opera: records 66-86 (21) and emitters 89-117 (29). This is over d2s's
    SE_RECS 8 / SE_EMS 12.
  * Opera: records 87-89 (3) and emitters 118-121 (4). This fits.
  * Records used by name in the code:
    * 0x50 / 0x51: the stair-throw thumps;
    * 0x55 / 0x56 and 0x6F-0x75: collapse event / fire loops (stopped on reset).
  * The rest are triggered from `BurningOpera_ProcessStageSE` state.
* **Reverb.** Rooms 37 / 111 (0x0A) and 38 / 112 (0x0B), one per stage: no area rooms
  (`area_rooms` 0) and no slow-motion rooms by area (`area_slow` 0).
* **Footsteps / body falls.** Surface 0 everywhere (FUN_0014AF60 returns 0); footstep
  table 0x697970, common body-fall rows.

## 7. Replays

**DOA2U.** Each replay frame keeps 7 bytes at ReplayDataPtr +0x44, packed by
Opera_PackStateBits 0x1F03E0 from the state block at 0xE381C0 (0x14 dwords):

| Bytes | Holds |
|---|---|
| byte 0 bits | +0x00, +0x04, +0x20-+0x34 (the splat marks and the six event used flags) |
| byte 1 | low nibble the event index +0x38 (0xE381F8); bits 4-7 +0x40-+0x4C |
| bytes 2-3 | nibbles +0x10 / +0x14 and +0x08 / +0x0C (the splat point index per fighter, and the marks) |
| bytes 4-5 | +0x18 / +0x1C (the splat timers) |
| byte 6 | +0x3C (the event frame 0xE381FC) |

* **Playback.** In BATTLE_STATE_REPLAY, or OVER with 0x875C10 == 4,
  `*_LoadReplayState` unpacks from the frame (0x8A7EDC) **instead of** running the event
  selection.
* **Seeks.** The particle systems run backwards on negative frame steps and reset on
  steps > 5.

**DOA3** records fighter state per frame (STAGE_SELECTION_AND_REPLAY.md §5).
ReplayApplyStageState 0x9A250 restores the tier bytes and re-runs SetupFloorAndWalls on a
change. The plan for opera.c:

* **Record.** Keep a per-frame host record of the same 7 bytes, in the snapshot ring
  planned at 0x99F10 / 0x99D00 / 0x9A060 / 0x9A130. Use a host RNG for the flicker and
  emitters, seeded per round, so the replay matches.
* **Falls in a replay.** A replay that crosses a fall changes the tier, and so the area,
  mid-replay. Through `d2s_after_floor` that currently resets the whole stage
  (STAGE_SELECTION_AND_REPLAY.md §5.2). Opera must:
  * keep the collapse-event state across that reset;
  * take the area from 0xC59863 through the {0,1,1,2,2} map.
* **The fall camera shot** in a replay: DOA3 replays the camera from its own record; check
  that the tier-3 shot is not re-requested.

## 8. Suggested build order

1. **Shared core first** (section 10): D2S_AREAS 3, D2S_COUNT +2, the replayer forms, SE
   limits and bank size, a datadvd.afs source for OH2, `move_bounds_src` 0x0A / 0x0B, the
   tier-partner relocation.
2. **0x0A, area 0 alone.** The ground, walls (0x16 / 0x21 temporarily as 10 so nobody
   falls), static scenery draw, lights, fog, SE loops, Stage Select row, art, flyby.
   Check the 0x1F rails and pillars and the back wall's 1.2 threshold.
3. **The centre drop** (tier 3 to area 2). Make 0x16 0xE and add `op_tier_switch` (Koku
   An's pattern, type 2 in place), the area map, shot 0x649D20, and 30 fall damage.
   Then area 2's walls (0x17 cut, 0x1A low).
4. **The corners to the stairs** (tiers 1 / 2, area 1). Make 0x21 0xE, apply the side
   rule from the fighter x, and add the host stair switch (immediate, plus
   BeginAirborneStageFall above 1.0). Then **tier 4** from the stairs to area 2.
5. **Stage-fall throws on the stairs:** the host port of HandleStageFallThrowMoves (raw
   floor 6/7 band, landing move, switch to 4) and the stage-front fall throw (side by x).
6. **0x0B Opera:** a second StageDef on the same grounds, the reflection (d2s_mirror.c),
   the glow and light shafts, and the Time Attack swap or the Stage Select variant.
7. **Burning Opera effects:**
   1. fire lights and fog flicker;
   2. fire / smoke emitters and embers;
   3. occlusion fades;
   4. banners;
   5. splat responses;
   6. collapse events with the camera shake;
   7. debris on area 3;
   8. animated scenery;
   9. the post effect last (shader).
8. **Replays** (§7) and hand tests (the §4.3 table, a replay across each fall, Time Attack
   reaching 0x0B).

**Effort:** the falls and transitions are about Koku An's size plus the stairs, which are
new to DOA3. Burning Opera's effects (27 KB in 50 functions) are 3-5 sessions; Opera's
(6.6 KB) are about 1.

## 9. Risks and open questions

* **DOA3 has no stair transition and no HandleStageFallThrowMoves step.** These are the
  largest pieces of host logic; the DOA3 twins of the stage-fall throw rows need checking.
* **The 0x1F back wall at 1.20:** low or full depends on the float.
* **FUN_00101EC0's 30 for tier 3** needs a DOA3 hook (0xA68C0 has no default hook point).
* **0x0B lives in datadvd.afs.** The stage importer (DOA2U_HDD_NAME) serves datahdd.afs
  only, although the costume importer already imports datadvd.afs.
* **Burning Opera's work buffers** use StageDataAddresses[1] + 0x680000 (the xpr region).
  Size them before porting.
* **The 0x64A560 shot's last field** (4 here, 5 on Koku An) is the end condition. Check
  what 4 means before reusing `nk_fall_camera`.
* **Not checked:**
  * Battle Record random;
  * the meanings of the stage SE records other than 0x50 / 0x51;
  * the exact role of FUN_001F7630 / FUN_001F40A0 / FUN_001FA100 (named generically).

## 10. Notes for the shared core / other agents

* **D2S_AREAS** must be >= 3 (Opera's fighter areas). Area 3 stays host-side. **D2S_COUNT**
  +2 (two ids on the same grounds).
* **`replay_ground`** needs `0F 57 C0` / XORPS (area 0's refY; Ray House needs it too) and
  `33 C9` + `89 0D abs` (area 3's wall count, if area 3 is ever replayed).
* **SE limits:** SE_RECS >= 21 and SE_EMS >= 29 for Burning Opera. The stage SE bank
  buffer must hold 555,700 bytes (env_OH.wva).
* **`area_follows_tier`** must support a tier-to-area map ({0,1,1,2,2}), not only Koku
  An's identity. `area_slow[2]` and `area_rooms` are not needed for Opera.
* **`move_bounds_src`:** `case 0x0A: case 0x0B: *va = 0x440C78; *n = 1;` (every area).
  DOA2U applies it only when GetBoundaryMoveRequirementMatch == 1.
* **Fall damage:** DOA3 GetFallDamageForPlayer 0xA68C0 needs a per-tier case for
  imported stages (Opera tier 3 = 30). DOA2U FUN_00101EC0 values:
  * default 0x14;
  * White Storm lower 0x28 / 0x32;
  * Opera 0x14 / 0x1E;
  * Demon's Church lower 0x3C.
* **Stage-fall throws and stair transitions** (DOA2U 0x10EBE0, 0x101D60, 0x108200's
  immediate switch) have no DOA3 counterpart in ProcessStageTransition 0xA72A0. Any
  imported stage with stairs needs the same host code: Opera, and probably Suspension
  Bridge and White Storm. Worth a shared helper in d2s.c.
* **Variant groups 0x693370:** {12 1B 3F 40 41} Miyama, {01 0F} Aerial Gardens, {0A 0B}
  Opera. DOA2U's Time Attack single swaps a stage for a random member of its group.
  Ports of those stages need the same swap or a Stage Select variant (16-byte array
  relocation).
* **datadvd.afs** must become a stage source (Opera 0x0B; check the other datadvd
  stages).
* **FUN_00101E80** is White Storm upper only (the second landing move).
* **FUN_00101EC0** is the stage fall damage (from GetDamageToApply and
  ApplyDamageToFighters).
* **StartWallSplatReactions 0x107550's `STAGE_ID_OPERA` case** is unreachable: it sits in
  the state-4 branch and Opera is not in 0x101B80.
* **Not touched:** names and plates of 0x105380, 0x143B10, 0x10EBE0, 0x1441B0, 0x144660,
  0x101D60, 0x101EC0, 0x101E80, 0x107550, 0x108200, 0x14A380, 0x10BA60. Nothing was
  written to Default.xbe.

## 11. Ghidra changes (DOA2.xbe)

Every plate below ends with "doa3-recomp: <plan>". The program was saved.

* **Functions renamed with plates:**

  | Address | Name |
  |---|---|
  | 0x1F05F0 | `BurningOpera_HandleWallSplatEvent` |
  | 0x1F8CF0 | `Opera_HandleWallSplatEvent` |
  | 0x1F04F0 | `BurningOpera_DetectFallThrows` |
  | 0x1F8BF0 | `Opera_DetectFallThrows` |
  | 0x1F3270 | `BurningOpera_ProcessFallThrowSE` |
  | 0x1F97A0 | `Opera_ProcessFallThrowSE` |
  | 0x1F33E0 | `BurningOpera_ProcessOcclusionFades` |
  | 0x1F9910 | `Opera_ProcessOcclusionFades` |
  | 0x1F0800 | `BurningOpera_DrawSceneryList` |
  | 0x1F8EE0 | `Opera_DrawSceneryList` |
  | 0x1F7880 | `BurningOpera_ProcessFireLights` |
  | 0x1F5680 | `BurningOpera_ApplyFireLightFlicker` |
  | 0x1F6330 | `BurningOpera_ProcessFireEmitter` |
  | 0x1F6920 | `BurningOpera_ProcessFireEmitterB` |
  | 0x1F2ED0 | `BurningOpera_SelectCollapseEvent` |
  | 0x1F6130 | `BurningOpera_PlayCollapseEventCues` |
  | 0x1F7900 | `BurningOpera_ProcessParticleSystem` |
  | 0x1F7ED0 | `BurningOpera_ProcessDebrisSystem` |
  | 0x1F1F00 | `BurningOpera_SpawnWallSplatParticles` |
  | 0x1F22F0 | `BurningOpera_DrawAnimatedObjects` |
  | 0x1F6F10 | `BurningOpera_ProcessStageSE` |
  | 0x1F74D0 | `BurningOpera_ProcessStageState` |
  | 0x1F8920 | `BurningOpera_LoadReplayState` |
  | 0x1F2E60 | `BurningOpera_StoreReplayState` |
  | 0x1FB530 | `Opera_LoadReplayState` |
  | 0x1F96B0 | `Opera_StoreReplayState` |
  | 0x1FAAF0 | `Opera_DrawStageReflection` |
  | 0x1F7440 | `BurningOpera_CreateWorkBuffers` |
  | 0x1FB450 | `Opera_CreateRenderResources` |
  | 0x1FB4E0 | `Opera_DrawGlowPass` |
  | 0x1FB120 | `Opera_DrawLightShafts` |

* **Typed globals with plates:**

  | Address | Name | Type |
  |---|---|---|
  | 0x440C78 | `g_dwOperaMoveBoundarySet` | dword[2] |
  | 0x440C58 | `g_flOperaMoveBoundaryPoints` | float[8] |
  | 0xE381F8 | `g_dwBurningOperaEventIndex` | dword |
  | 0xE381FC | `g_dwBurningOperaEventFrame` | dword |

* **Already named before this work, left as they were:** the six callbacks
  (`BurningOpera_Init` / `_UpdateAndDraw` / `_Lifecycle`, `Opera_Init` /
  `_UpdateAndDraw` / `_Lifecycle`), `Opera_PackStateBits` 0x1F03E0 and
  `Opera_UnpackStateBits` 0x1F8B00.

## Offscreen buffers and bloom (2026-12-23)

The rule for every stage is STAGE_IMPORT_GUIDE.md section 29. On this stage:

* **Offscreen buffers** (Xbox size x Reflection resolution):
  * The floor's mirror target, 256 x 256 (in `op2_late`, see below).
* **Bloom**: Opera (0x0B) only: DOA2U's {div 3, threshold 0, TFACTOR 0.43}, slot 5 (0x1FB4E0, Init 0x1FB96B). Written in `op2_late`, but **not wired**: the stage's `k_g` row in d2s.c has no `late`, so neither the bloom nor anything else in `op_late` / `op2_late` (reflection, faded objects, flames) is drawn.
