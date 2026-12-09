# Great Wall (DOA2 Ultimate) as a DOA3 stage: research notes and port spec

Follows [STAGE_IMPORT_GUIDE.md](STAGE_IMPORT_GUIDE.md) and the shape of
[RAYHOUSE_PORT.md](RAYHOUSE_PORT.md). The multi-area parts build on
[KOKUAN_PORT.md](KOKUAN_PORT.md) (the only multi-area port that runs) and
[PRAIRIE_PORT.md](PRAIRIE_PORT.md) (the other stair stage). This is a research-complete
port spec; nothing is implemented. The DOA2U functions are already named `GreatWall_*`
in the DOA2.xbe Ghidra project. This research added the ground setups, the stage's data
tables and "doa3-recomp: <plan>" plates (section 11).

Great Wall is a walk down a stretch of the wall: a short top platform (area 0) with two
stairways down from it, one north and one south. The south stairway leads to a middle
platform (area 2), which has two more stairways to two bottom platforms (areas 4 and
6). The north stairway leads to a long lower platform (area 8). That makes nine areas:
five platforms joined by four stairways, all reached only by falling. Crenellations and
battlements line the platforms. 22 of those wall sections break when a fighter is
splatted into them. Flags wave, the camera fades scenery out of its way, dust rises from
the stairs, and there is a lens flare.

**DOA3 has no Great Wall.** None of DOA3's `STAGE_ID ` values (0x32-0x4D: Lorelei,
DOATEC HK inside / outside, Lost World, Ice Cave, Beach, Forest, Iron Hell, Danger Zone,
Pancratium, Azuchi, X-Octagon, Snow, Tao, Aqua Palace and the cutscene ids) is at this
location, so everything here is new to DOA3. Note: **DOA3's id 0x35 is DOATEC HK
(inside)**. DOA3 code that compares the stage with 0x35 is not about Great Wall (for
example the case 3 y threshold in DOA3's `ProcessStageTransition` 0xA72A0).

## Status

**Core (rollback.487, STAGE_IMPORT_GUIDE.md 23): built, but multi-tier work is PAUSED (the user, 2026-12-08), and nothing below is tested in a fight.** Built: up to 9 areas, the real area held host-side (`d2s_area`) while the tier byte stays 0 / 1, the per-area height scale (`g_d2s_hscale` in 0xDBE20 / 0xDBFF0 / 0xDC0E0). DOA2U's 0x21 cliff edges can map to DOA3's 0xE stage-fall-throw edge in the AreaDef; the default is off while paused. Multi-area data goes in `D2STiers` through `d2s_tiers_set` (next area, fall damage, landing, scripted fall shots, jump anchors, fall edges, stairs, immediate switch). Ready too: 9 areas and the run-time wall retype for the breaks (`d2s_wall_set_type`, restored when the round resets). Drop 1.0 comes through the copied transition row.

| Step | State | Where |
|---|---|---|
| 1 Files, T: names, a DOA3 id in 0x4E-0x5D, file row | not started | d2s.c, doa2u_stage.c |
| 2 Ground, walls, floor (converter): **9 areas + area 8's raised ground**; dat sections 9 and 10 kept | not started. **Blockers:** `D2S_AREAS` 2 -> 9; the height scale (areas 1, 3, 5, 6, 7 are not /1024); three new replayer forms; `out_src[8]` too small | doa2u_stage.c, gen hand edits |
| 3 Stage Select (singles row 14; not in Tag), art, flyby; Random / Story filler; reverb 82 / 156; lights, fog | not started | d2s.c |
| 4 Sound: env_LC.wva (454,180 bytes) + SE records 390-426 / emitters 796-879 | not started; **needs `SE_RECS` >= 37, `SE_EMS` >= 84 and the bigger stage SE bank** (shared core) | d2s.c |
| 5 Stage code: the effect inventory below (section 5) | not started | new greatwall.c |
| 6 Props | none (prop interface 0x6E3360[0x35] = 0) | |
| 7 Wall breaks (22 battlement sections, type 0x1F) | not started; needs the shared "on DOA3 splat" hook and retyping a cut wall from full (10) to low (0x14) | greatwall.c, d2s.c |
| 8 Danger zones: falls between areas, the area 2 fall edges, the area 8 move boundary | not started; needs the host tier switch, the shared stair rule, the drop offset 1.0, fall damage, the fall camera | greatwall.c, d2s.c, recomp_manual.c |
| 9 Replays | not started: area at the round's start, break bits, per-frame snapshot (shared ring) | greatwall.c, d2s.c |
| 10 Online | off (as the other imported stages); DOA2U's `GreatWall_SyncBreakSegments` net half is not ported | |

## 1. Identity

| | |
|---|---|
| STAGE_ID | `STAGE_ID_GREAT_WALL` **0x35**, nine areas (`SubStageID` = `TransitionID` 0-8), not linked to another stage id |
| Files | `StageFileIDs` 0x693C30: 737 / 738 -> `GameFileList` 0xC70001 / 0xC80001 = datahdd.afs partition 1 entries **199 / 200**: `stage_LC.xpr` 6,117,376 bytes, `sLC_dat.bin` **518,964 bytes** (the largest DOA2U dat; fits the 1 MB dat region of rollback.485) |
| Ambience bank | `g_awStageEnvBankFileIds` 0x693D90 + 0x35 * 2 = file 1386 = `env_LC.wva` (datahdd.afs 412), **454,180 bytes** (over `SE_BANK_MAX` 0x36000) |
| Callbacks | `StageDrawFuncTables[0x35]` (0x6E2F78 + 0x35 * 4 -> 0x7372B8): `GreatWall_Init` 0x1CA3A0, `GreatWall_UpdateAndDraw` 0x1CA460, `GreatWall_Lifecycle` 0x1C9AA0 |
| Code | 0x1C6930-0x1CA72A: 41 functions, about 15.9 KB. Ground setups 0x142C50-0x1433FF (9, section 3) |
| Props | none: prop interface table 0x6E3360 + id * 4 (Prairie's correction of the guide's 0x6E3480) gives 0 |
| Footsteps | `GetStageSurfaceType` 0x14A4C0 has no Great Wall case: surface 0 everywhere |
| Reverb | rooms **82 / 156** (0x6E3128 + 0x35 * 8: room, slow-motion room; `GetStageSlowMotionReverbRoom` 0x14A140 takes the second). One room for every area; the stage code sets no reverb |
| Stage SE row | 0x7AD248 + 0x35 * 12 = {18, 24, 24}: records **390-426** (0x186-0x1AA, 37), emitters **796-879** (84) |
| Flyby | 0x63FC90 + 0x35 * 8 -> list 0x63FC70, 1 entry {0x4A, 0x21} |
| Start positions | 0x693230 row 8 {0x35, 1, 0x693160}: centre (0, 0), angle 0x471C, distance 2.0 (area 0) |
| Lights / fog | stage lights 0x6C9BF8 + 0x35 * 0x140; fog row 0x6C9318 + 0x35 * 0x20 = 0x6C99B8; fighter lights 0x6CF4B8 + 0x35 * 0x140 (d2s rows, as every port) |
| Transition row | `TransitionDefinitions` 0x6A7E98, Great Wall's row 0x6A7FAC: type **2** (in-file area switch), extra 0, **drop offset 1.0** (Koku An and Prairie: 0) |

## 2. Reachability (which modes reach which area)

| Mode | DOA2U | Great Wall |
|---|---|---|
| Stage Select, singles | `g_abStageSelectRows` 0x6E22A4, span {0, 16}: row **14** (0x6E23F4): +0xD id 0x35, name sprite 0x49, preview 0x0F (set 5, spStgsel.xpr) | yes |
| Stage Select, Tag | span {0x10, 5}: rows 16-20 (ids 0x09, 0x38, 0x37, 0x33, 0x36) | **no** |
| Random, singles | pool 0x692BD0 (21 ids) | yes (entry 16) |
| Random, Tag | pool 0x692BC8 {9, 0x37, 0x38, 0x33, 0x36} | no |
| Story | `StoryModeDefs` 0x692658 + story * 0x54, fixed stage at +6 + k * 12: **story 6, slot 3** (k = 3) is Great Wall; free slots come from the filler pool 0x692BA4 (20 ids, includes 0x35) | yes (fixed once, filler elsewhere) |
| Survival | Danger Zone only | no |
| Start of every fight | area 0 (start row above); the area carries over between rounds (5.5) | |
| Areas 1-8 | **only by falling** (section 4) | |

The DOA3 side needs the shared selection work of STAGE_SELECTION_AND_REPLAY.md: the
16-byte variant array 0x9B79C0 (a third imported singles stage reads garbage), the
Story / automatic-pick pools (Story 0x303488; `GetNextFightStage` 0x77DC0 tables
0x3034D0 / 0x30E3B8 / 0x30E3C8 / 0x3034B8; attract 0x30E3A8) and the tier-partner
table 0x2FF818, read out of range for ids >= 0x4E. Great Wall is a singles stage, so
the Tag list (built inline at 0xD8470) is not needed.

## 3. Ground (the dat)

### 3.1 Dat layout

`sLC_dat.bin`: top[0] = 48 -> 12 offsets {0x30, 0x9480, 0xE2F8, 0x1A168, 0x22BE0,
0x33E54, 0x39F40, 0x55528, 0x5D6D4, 0x77A90, 0x77CC4, 0}.

| Section | What | Reader |
|---|---|---|
| 0-8 | area k's ground: {grid, wall vertices (x, y, z), wall definitions (8 bytes)}; section 8 also has +0xC / +0x10 / +0x14 for the raised ground (`Ground::OtherData`) | the area's setup (3.2), each reading `[dat + k * 4]` |
| 9 | breakable wall records, per area {u32 count, count x 0x18: f32 centre x, y, z, w; +0x10 u16 break group; +0x12 u16 wall index; +0x14 u8 state} | `GreatWall_LoadParseDataTables` 0x1C77E0 |
| 10 | occlusion fade boxes (offset table at +0x14; box at +0x10..+0x1C) | `GreatWall_UpdateOcclusionFades` 0x1C84E0 |
| 11 | empty (0) | |

**The converter must keep sections 9 and 10.** With nine grounds, the raised ground and
two kept sections, the stage needs 12 output sections: `out_src[8]` must grow.

### 3.2 The nine areas

`SetupFloorAndWalls` 0x143B10 case 0x35 calls the area's setup by `SubStageID` (area k =
dat section k). Every area has cell 0.25.

| Area | Kind | Setup | Grid | Height scale | ref y | x | z | Walls |
|---|---|---|---|---|---|---|---|---|
| 0 | top platform (start) | `GreatWall_ApplyGroundArea0` 0x142C50 | 133 x 137 | 1024 | 0 | -16.25..16.75 | -17.25..16.75 | 75 |
| 1 | stairs south, 0 -> 2 | `..Area1` 0x142D20 | 78 x 114 | **256** | -19.9 | -8.5..10.75 | -33.5..-5.25 | 114 |
| 2 | middle platform | `..Area2` 0x142E00 | 157 x 149 | 1024 | -21.048 | -14..25 | -51.5..-14.5 | 97 |
| 3 | stairs, 2 -> 4 | `..Area3` 0x142EE0 | 122 x 136 | **256** | -33.765 | -13.5..16.75 | -61.75..-28 | 112 |
| 4 | bottom platform (west) | `..Area4` 0x142FC0 | 187 x 184 | 1024 | -33.8 | -30..16.5 | -80..-34.25 | 71 |
| 5 | stairs, 2 -> 6 | `..Area5` 0x1430A0 | 121 x 93 | **256** | -34.618 | 9..39 | -48.5..-25.5 | 114 |
| 6 | bottom platform (east) | `..Area6` 0x143180 | 182 x 300 | **512** | -37.718 | 13.25..58.5 | -81.75..-7 | 144 |
| 7 | stairs north, 0 -> 8 | `..Area7` 0x143260 | 96 x 161 | **204.8** | -24.668 | -9.5..14.25 | 4.75..44.75 | 113 |
| 8 | lower platform (north) | `..Area8` 0x143340 | 208 x 223 | 1024 | -24.664 | -14.25..37.5 | 22.75..78.25 | 119 |
| 8 (raised) | `Ground::OtherData` | same | 76 x 80 | 1024 | -20.596 | 7..25.75 | 42.5..62.25 | 6 (0xD x5, 0xE x1) |

**The replayer needs new forms** (`replay_ground` knows only `F3 0F 10/11 modrm05` and
`C7 05`): `XORPS` for a 0.0 (area 0's ref y); `MOV EDX, imm32` then `MOV [moffs], EDX`
(e.g. `MOV EDX, 0x72` -> 0xE0D6B0 and 0xE0D65C); one XMM register stored to two fields
(area 0: max x = max z = 16.75). These are the same forms Ray House needs.

### 3.3 Height scale (shared-core blocker)

DOA2U's `SampleHeight` 0x146E90 divides by `Ground::Data.HeightScaleFactor` (+4). DOA3
multiplies by the constant 0x2511BC (= 1/1024), in `sub_000DBE20`, `sub_000DBFF0` and
`sub_000DC0E0` (12 uses) and `sub_00082220`. DOA3's ground block 0x9B80E0 has no scale
field. The stairs drop 14-18 units in one area, which 12 bits at 1/1024 (4.0 at most)
cannot hold. This is the plan of PRAIRIE_PORT.md 3.3, which Great Wall needs on five
areas:

* a guest float that the host sets per area (1/1024, 1/512, 1/256, 1/204.8), read in
  place of 0x2511BC by hand edits at the readers above (check that 0x82220 reads ground
  heights first);
* a scale per area in the converter's `AreaDef`. `ground_y` (doa2u_stage.c, `/ 1024.0f`)
  must use it, because it also cuts the walls at 1.2.

DOA2U's `SampleHeight` also returns refY + 10000 for cells of value 0xE in the raised
ground (a cell that is not ground).

### 3.4 Floor values

| Area | Values (DOA2U) | Where |
|---|---|---|
| 0 | 0, 15 | 0 = the ring (x -4.2..4, z -4.8..4.5); 15 elsewhere |
| 1, 3, 5, 7 (stairs) | 0, 15, 7; 3 and 5 also 6 | 0 = the steps; 15 outside; **7 = the landing at the foot, at the lower platform's level** (area 1: z -33..-25, y -18.9); 6 = a small strip by the foot |
| 2, 4, 6, 8 | 0, 15 | |
| 8 (raised) | 10 (2,250), 13 (359), 14 (47), 15 (3,424) | 10 is where `GreatWall_UpdateTransitionEvents` spawns a splash at y -19.6 (water or a pool; not identified) |

DOA2U uses 6 and 7 for the stair rule and the tumble (`HandleStageFallThrowMoves`
0x10EBE0), and 7 for the slam damage of a fighter landing there (`FUN_00107170`:
GetDamageToApply * 0.1601 + 4). **DOA3 has the same floor-7 rule** in `FUN_000A6980`
(GetFloorMaterialAt == 7), scaled by the danger-level table 0x2D3B60[0x5A27FC].

### 3.5 Wall types

| DOA2U | Areas (count) | What | DOA3 |
|---|---|---|---|
| 0x10 | all; the stairs' side walls up to 7.5 tall | no splat | 8 |
| 0x12 | 2 (30), 4 (4), 6 (15), 8 (23) | splat, full | 10 |
| 0x16 | 0 (13): the openings at z +4.92 (north) and z -4.93 (south), height 0-0.9 | **pass-through** (WallSplatState 3): where a fighter is knocked off the top platform onto a stairway | **0xE** (as Koku An and Prairie) |
| 0x17 | 0 (13), 2 (27), 4 (23), 6 (52), 8 (22) | low by height (1.57-1.69, some 0.77) | CUT (10 / 0x14 at 1.2) |
| 0x1A | 6 (18) | low always | 0x14 |
| 0x1F | 0 (14; the sides at x +-4.36), 2 (6), 4 (17), 6 (3), 8 (8) | **breakable battlement**, low by height, 1.66-1.69 tall: full until broken (section 7) | CUT -> 10; 0x14 once broken |
| 0x21 | 2 (5): (4..9, -36..-39) height about 1.0, and x 14.7 height 0-2.45 | **ledge**: pass-through, and the wall that turns a throw into its stair-fall variant (`CheckStageFallThrow` 0x10BEC0) | **0xE** (DOA3's kind-0 fall throws want a 0xE wall within reach) |
| 0xFE | all | not a wall (end / filler) | as the converter's default |
| 0xD / 0xE | 8 raised (5 / 1) | the raised ground's rim: not yet identified | open |

Suggested converter rows: floors 0 -> 0, 15 -> 8 (DOA3's danger floor), **7 -> 7** (the
same slam rule in DOA3; check that 0x2D3B60[0x5A27FC] is DOA2U's {0.1601, 4.0}),
**6 -> 0** (DOA3's 6 slips; DOA2U's 6 here does not). Keep DOA2U's own values in
`s_floor2u` for the stair rule and the tumble. Area 8's raised ground: merge it into
area 8's grid at conversion (its 10 / 13 cells over the base, 14 a blocker, 15 keeps the
base) after checking how DOA2U's `GetGroundHeight` combines `Data` and `OtherData`.

## 4. Transitions (the areas and how a fighter moves between them)

### 4.1 The area graph

`GetNextTransitionID` 0x1441B0 (case 0x35, by `SubStageID`); `SetupSubStage` 0x144660
sets `SubStageID` = `TransitionID`.

```
                 area 0 (top platform, start)
          z < 0 /                       \ z >= 0
   area 1 (stairs S)                 area 7 (stairs N)
          |                                  |
   area 2 (middle platform)          area 8 (lower platform, end)
   x < 10 /          \ x >= 10
 area 3 (stairs)   area 5 (stairs)
       |                  |
 area 4 (end)       area 6 (end)
```

| From | Rule | To |
|---|---|---|
| 0 | the faller's z >= 0 | 7 |
| 0 | otherwise | 1 |
| 1 | - | 2 |
| 2 | the faller's x >= 10 | 5 |
| 2 | otherwise | 3 |
| 3 | - | 4 |
| 5 | - | 6 |
| 7 | - | 8 |
| 4, 6, 8 | none: returns the current `TransitionID` (no more falls) | - |

`IsStairTransition` 0x101D60 is true for Great Wall's TransitionID 1, 3, 5, 7.

### 4.2 What moves a fighter

1. **A stage fall** (`DetectStageFall` 0x107FD0 = DOA3 0xA77B0). A fighter knocked or
   thrown through a pass-through wall (0x16 / 0x21, WallSplatState 3) with all nine
   skeleton probes over floor 15 sets InStageFall. Great Wall is **not** an
   over-the-wall stage (`IsStageFallOverWallAllowed` 0x101B80), not in the danger-stage
   group 0x101B10 and not in the secondary group 0x101C70.
2. **The switch** (`UpdateWallAndFallingInteractions` 0x108200, TransitionState 0/1).
   * On a platform: once the faller's physics y is down to `GetGroundHeightWithVault` +
     the drop offset **1.0** (not throwing, or a throw listed in 0x6A8210).
   * **The stair rule:** in a stair area (`IsStairTransition` of the current
     TransitionID) the switch is at once.
   * The switch is `FUN_00102DC0`: `FUN_00145010` (TransitionID from the faller's x / z),
     `GetTransitionData`, `InitStageCollisionData`, `SetupSubStage`.
   * Leaving a stair area, each fighter more than 1.0 above the new ground starts
     `BeginAirborneStageFall` 0x107F20 (DOA3 0xA92C0).
   * If a 0x6A8210 throw (Hayabusa 0x150 / 0x19C / 0x1AA / 0x1B8, Tengu 0x12D, by
     `OtherOtherMoveID`) is active when the switch lands in a stair area, a **second
     switch** follows at once (LAB_00108650): the throw skips the stairway.
   * Then TransitionState 2, `StageTransitionPhase` 1, `StartStageFallLanding` 0xF29D0
     and `StartStageTransitionJump` 0x1027B0 for both fighters.
   * 0xDF3C6A == 2 (the time-out fall) drops both fighters (move 0x38).
3. **Stair-fall throws** (`CheckStageFallThrow` 0x10BEC0). A throw in
   `g_awStageFallThrowMoves` 0x4417F0 (30 rows of 28 bytes: {fighter, 0x7F, throw, fall,
   landing, landing2, ..., f32 reach at +20}; fall chains for Zack, Tina, Jann Lee, Bass,
   Leon and Tengu) becomes its fall variant near a **0x21** wall. Only area 2 has 0x21
   walls, so on Great Wall these throws start only at the heads of stairways 3 and 5. The
   fighters are placed from the anchor table 0x69EED8 rows {0x35, T}:

   | Row | TransitionID | Entries (start -> end, x, y, z) |
   |---|---|---|
   | 0x69EF20 | 1 | 0x43E5D8: (-0.5, 0, -6.5) -> (-0.3, -5, -8) |
   | 0x69EF2C | 3 | 0x43E5F8: (6.5, -18.75, -37.5) -> (5.5, -20.3, -39); (5.145, -19.257, -39.537) -> (4.727, -21.29, -40.148) |
   | 0x69EF38 | 5 | 0x43E638: (15.5, -19.7, -36.5) -> (16.5, -21.3, -36.5); (17.05, -20.03, -36.5) -> (18.08, -22.48, -36.5) |
   | 0x69EF44 | 7 | 0x43E678: (0.725, 0, 6.5) -> (0.8, -5, 7.5) |

   Rows T1 / T7 sit beyond area 0's openings, but area 0 has no 0x21 wall in the dat, so
   they look unused.
   `HandleStageFallThrowMoves` 0x10EBE0 then runs the tumble: on the fall move it samples
   the ground ahead and behind (reach at +20) and on floor 6 / 7 plays the landing move.
   On the landing move in a stair area, when **both** fighters are on 6 / 7, it calls
   `FUN_00102DC0`: the switch to the platform below.
4. **The other fighter's jump** (`StartStageTransitionJump` 0x1027B0 = DOA3 0xA6F80).
   `GetStageTransitionAnchor` 0x14B010 -> `GreatWall_GetTransitionAnchorPos` 0x1C9A20
   gives a fixed start for TransitionID 3 (6.765, -19.21, -37.32) and 5 (14.24, -19.9,
   -37.51): the heads of the two lower stairways. The other transitions have none (the
   jumper starts where it stands).

### 4.3 Danger walls (`QueryStageBoundaryAndDangerWalls` 0x105380)

| Case | When | Data | Effect |
|---|---|---|---|
| Fall edges | TransitionID **2**, a fighter FALLING with `StageTransitionPhase` 0 | 4 sets at 0x440DA8 (8 bytes each: {points, count 2}) -> segments 0x440D68: (6.5, -42) - (9.3, -37.75); (4.75, -35.65) - (2.6, -39.6); (16.5, -34.3) - (13.2, -34.0); (13.5, -39) - (16.5, -38.75) | wall type 0x19; the air velocity reflected at half speed. They are the edges of the stairway heads on area 2 |
| Move boundary | TransitionID **8**, `GetBoundaryMoveRequirementMatch` 0x10B960 >= 1 | 1 set at 0x440A88 -> segment 0x440A78: (12.7, 48.4) - (9.27, 53.2) | type 0x11, both fighters NoMove on a new animation. It is at the raised ground |

### 4.4 Camera and fade

* **Camera.** At a `StageTransitionPhase` change `SelectCameraStateForBattlePhase`
  0x3C8D0 asks for state 0x1B (`ProcessScriptedStageCamera` 0x32A90): 0x2F120 is true
  for Great Wall only in cutscene 0x91, and 0x2F5E0 (table 0x646A60) and 0x2F950 do not
  name it. The shot comes from 0x64A560 ({script, keyframes, stage, TransitionID,
  fighter}, 20 bytes):

  | TransitionID | Shots |
  |---|---|
  | 1 | 0x647628 (3 keyframes), 0x647740 (2) |
  | 7 | 0x6477F8 (3), 0x647910 (2) |
  | 3 | 0x6479C8 (2), 0x647A80 (2) |
  | 5 | 0x647B38 (2), 0x647BF0 (2) |
  | 2 | 0x64A380 (1) for a Hayabusa (4) / Tengu (0x11) stage-fall throw (rows 25 / 55) |
  | 8 | 0x64A3E0 (1), the same throws (rows 26 / 56) |
  | 4, 6; 2 / 8 without those throws | the catch-all row 167, 0x647388 (stage, T, fighter -1) |

  `ProcessStageTransitionCamera` 0x33780 (state 6) runs mode 0 (0x2FB20) on Great Wall.
  The camera state 3 script 0x2F2E0 returns 0x1D8 in cutscene 0x91, and 0x7B / 0x7C when
  a stage-fall throw is active at TransitionID 2 / 8.
* **Fade.** No screen fade. `GreatWall_UpdateOcclusionFades` (5 #4) runs at rate 1.0 on
  a camera cut and is forced on in the stairs and in camera states 6 / 0x1B.

### 4.5 Damage and round state

* **Damage.** `FUN_00101EC0` (from `GetDamageToApply` / `ApplyDamageToFighters`, when
  `AnotherMoveRequirementThing(id, 6)`): Great Wall TransitionID 1 / 7 = **30**, 2 / 8 =
  **40**, 3 / 4 / 5 / 6 = **20**. DOA3's twin is `GetFallDamageForPlayer` 0xA68C0 (a
  switch on StageBank, default 20): override it for the new id by the host's area. The
  floor-7 slam at a stair's foot adds its own damage (3.4).
* **Round state.** The area carries over to the next round (Koku An, Prairie). `Init`
  calls `GreatWall_RestoreDataTableRecords` 0x1C7880, which mends every broken
  battlement (adds the 1.0 back) at each `StageWorkReset`.
* **Replay of a fall** (section 8).

### 4.6 Mapping onto DOA3 (rule: feed DOA3's mechanism DOA2U's data)

| DOA2U piece | DOA3 mechanism | Port |
|---|---|---|
| Pass-through 0x16 / 0x21 | 0xE, `ClassifyWallSplatOnWallHit` 0xA8EC0 + 0xA6D90 (state 3) | convert both to 0xE |
| Danger floor 15, `DetectStageFall` | `ProcessFighterWallContacts` 0x93210 (+0x51 = 0xF on floor >= 8), `DetectStageFall` 0xA77B0 | floor 15 -> 8 |
| The switch (type 2 row) | `ProcessStageTransition` 0xA72A0, `ApplyStageTierSwitch` 0xA8510 (type 2 branch: `SetupFloorAndWalls`; next tier from 0x21FC58 via 0xA8370) | **override 0xA8510** for the new id as `nk_tier_switch`: next area from 4.1 (the faller's x / z), `d2s_set_area`. Keep A_TIER 0xC59863 at 0 / 1 and the real area in a host variable (PRAIRIE_PORT.md 8) |
| Drop offset 1.0 | `FindStageTransitionDefinition`-like 0xA8420 (table 0x21FC58; no row -> 0) | return 1.0 for the new id |
| Stair rule (areas 1 / 3 / 5 / 7) | none: 0xA72A0's immediate-switch test names only 0xC / 0x29 (dead ids) and 0x9B273A == 2 | hand edit in 0xA72A0 case 0/1: "imported stage in a stair area" also switches at once; after it, fighters > 1.0 above the new ground -> DOA3 `BeginAirborneStageFall` 0xA92C0 |
| 0x6A8210 throw skips the stairs | DOA3's kind-0 fall throws (0xA96A0, rows 0x2D3CD8 / 0x2D3D68: DOA3's own moves) | after a switch into a stair area while one of DOA3's kind-0 throws is active, switch again |
| Stair-fall throws at 0x21, anchors 0x69EED8, the tumble (`HandleStageFallThrowMoves`) | **no DOA3 twin** for the tumble; DOA3's kind-0 throws are its 6 rows, not DOA2U's 30 | shared-core host code (PRAIRIE_PORT.md 8) reading `s_floor2u` 6 / 7; whether DOA3's characters have tumble / landing moves is open |
| Jump start T3 / T5 | 0xA6F80 reads 0x9B26C4 / 0x9B2832 | fill 0x9B26C4 from 4.2 #4 (as `nk_jump_anchor`) |
| Fall edges (area 2) | IsFighterOnAirTrajectory 0xA28C0, air velocity 0x5CE7D8 / 0x5CE764 | Koku An's `fall_edges`, generalised to a per-area segment list in d2s |
| Move boundary (area 8) | 0xAA8C0 (lists 0x2D2F40 / 0x2D2F90, then 0xAA6A0 on the same 8-byte sets, type 9) | `move_bounds_src` for area 8: the set at 0x440A88 |
| Over-the-wall falls (`StartWallSplatReactions` 0xA7990, `IsFullWallSplatType` 0xAB240) | not used: Great Wall has no fall-over walls | check the new id takes 0xAB240's default for 8 / 10 / 0x14 / 0xE; do not approve it in 0xABAE0 / 0xABB80 |
| Fall damage | 0xA68C0 | by area (4.5) |
| Camera | 0x21DD0 (state 6), 0x244C0 | Koku An's `nk_fall_camera`, generalised, with the rows of 4.4 |
| Floor-7 slam | 0xA6980 | floor 7 -> 7 |
| Reverb | one room | nothing per area |

### 4.7 Suggested build order

1. **Area 0 alone** (scale 1024): files, id, select row, ground and walls (0x16 -> 0xE,
   15 -> 8), lights, fog, sound. Falls off the platform must not crash: until step 3,
   keep the fighters in (floor 15 -> 0 in a test build, or the host refuses the switch).
2. **Shared core:** `D2S_AREAS` 9 and a host area variable; the height-scale float and
   its hand edits; the replayer forms; `out_src` and the kept sections; a debug switch
   that starts a fight in any area (as Koku An's `s_test_area`). Check every area's
   ground with the combat debug views.
3. **0 -> 1 -> 2:** the 0xA8510 override, the drop offset, the stair rule, the fall
   damage, the camera. Then **0 -> 7 -> 8**.
4. **2 -> 3 -> 4 and 2 -> 5 -> 6:** the x >= 10 rule, the area 2 fall edges, the jump
   anchors.
5. **Breaks** (section 7) and their replay bits.
6. **Effects** (section 5) area by area.
7. **Stair-fall throws and the tumble** (shared core), the 0x6A8210 double switch, the
   area 8 move boundary and raised ground.
8. **Replays** (section 8) and the selection blockers (section 2).

## 5. Effect inventory

Every call of `GreatWall_UpdateAndDraw` 0x1CA460 and `GreatWall_Lifecycle` 0x1C9AA0 /
`GreatWall_Init` 0x1CA3A0, in order. "Both" = fight and flyby reel.

| # | What | DOA2U | When | Port |
|---|---|---|---|---|
| 1 | Lifecycle 1: scratch base = StageDataAddresses[slot][2]; particle pool; object ids (3, 0x31-0x41) via 0x26BD20; parse dat section 9. Lifecycle 2: release shaders | `GreatWall_Lifecycle`, `GreatWall_LoadSetupParticlePool` 0x1C7050, `GreatWall_LoadRegisterObjectIds` 0x1C7980, `GreatWall_LoadParseDataTables` 0x1C77E0 | load | greatwall.c, host buffers |
| 2 | Init: clear the pending break; mend breaks; animated props; break groups; particles; rotation 0; effect emitter (object 2, StageFx block type 3, 0x26D610(-48.0)); sway; lens flare reset 0x276910(0); 0x44 fades to 1.0; object +0x374 render flags; bone-ground particle init 0x26F1D0(objects +0x378 / +0x37C / +0x380, 1.0) | `GreatWall_Init`, `_RestoreDataTableRecords` 0x1C7880, `_InitAnimatedProps` 0x1C7F50, `_ResetBreakGroups` 0x1C6B90, `_ResetParticlePool` 0x1C70B0, `_InitEffectEmitter` 0x1CA330, `_InitSwayObjects` 0x1C7A70 | round start | greatwall.c |
| 3 | On a TransitionID change: clear the pending break; in a stair area pick 0xE31198 from which fighters 0x2F0C0 reports | `GreatWall_UpdateAndDraw` | fight | greatwall.c |
| 4 | Break sync (net + replay record +0x44 / +0x45..) | `GreatWall_SyncBreakSegments` 0x1C8F60 | both | replay half only (section 8) |
| 5 | Base matrix = world + (0, 1, 0); a camera-facing matrix 0xE31150 | `GreatWall_BaseMatrix` | both | greatwall.c |
| 6 | Sway objects: 9 entries 0x73C340, global phase 0x73C528, an extra 35-degree swing on the transition to area 5 | `GreatWall_UpdateSwayObjects` 0x1C7C60 | both | greatwall.c |
| 7 | Lens flare occlusion pass on 0x737350; extra effect 5 = `GreatWall_DrawFx737350` 0x1C84A0 -> draw 0x276EE0(0x7373A0, 0x737350); extra effect 1 stubbed | 0x2775B0, 0x276EE0 | both | the shared lens flare (MIYAMA_PORT.md) |
| 8 | Occlusion fades: 0x44 states (16 bytes, `GreatWall_FadeStates`); camera-to-bone line tests 0x14B4D0, near plane 0x14B5E0; boxes from dat section 10 and the animated props; rate 1.0 on a cut, else 0.1 | `GreatWall_UpdateOcclusionFades` 0x1C84E0 | both | greatwall.c; **correct transparency order** |
| 9 | Fade object lists: 0x38 and 0xB entries | `GreatWall_DrawFadeObjectList` 0x1C6980, `_DrawFadeObjectList2` 0x1C69F0 | both | greatwall.c |
| 10 | Pending break -> break (section 7) | `GreatWall_ProcessPendingBreak` 0x1C9240 | fight | greatwall.c |
| 11 | Prop groups: 6 groups, table 0x73CEF8 | `GreatWall_DrawPropGroups` 0x1C8380 | both | greatwall.c |
| 12 | Opaque list: 0x43 objects at 0x7372C8 | `GreatWall_UpdateAndDraw` | both | d2s draw list |
| 13 | Repeated props: object 0x270 at 0x1A positions (0x73CA08); object 0x274 at 9 transforms (0x73CBA8) | `GreatWall_DrawRepeatedProps` 0x1C8260 | both | greatwall.c |
| 14 | Instanced props: 8 transforms 0x737A80; objects 0x1D4 / 0x1D8; instanced object 0x314 via 0x287DD0 (matrices 0x855C10) | `GreatWall_DrawInstancedProps` 0x1C6A60 | both | greatwall.c |
| 15 | Flags / banners: 0x1A props (0x24 bytes, 0x73C59C), a 30-object flipbook (list 0x73C548), placement per area via 0x73C9E4[SubStageID] | `GreatWall_UpdateAnimatedProps` 0x1C8040, `_DrawAnimatedProps` 0x1C8170 | both | greatwall.c |
| 16 | A turning object: work +0x2F8 rotated by +2 per frame (0xE3119C, frozen with StageAnimFrozen); work +0x374 drawn static | `GreatWall_UpdateAndDraw` | both | greatwall.c |
| 17 | Slot effect 0x26D7C0(LAB_001C7A30, scratch) | shared StageFx | both | identify (open) |
| 18 | Object +300 (75) via DrawObjectEx(0x700, 1.0); 0x26C980; effect object +8 (2); 0x26CFE0 | shared StageFx | both | identify (open) |
| 19 | Break groups: 0x16 groups at 0x73C198 (0x10 bytes; pieces 0x44 bytes), gravity 0.00272 * frame step, stop at ref y - 10 | `GreatWall_UpdateBreakGroups` 0x1C6C00, `_DrawBreakGroups` 0x1C6D30 | both | greatwall.c |
| 20 | Particle pool: 60 x 0x34, objects 0xDE / 0xDF, update / draw by kind (+0x33) via `GreatWall_ParticleUpdateFuncs` / `DrawFuncs`; spawns SE loops 0x1A9 (area 1), 0x1AA (3 / 5), 0x1A8 (7) | `GreatWall_UpdateParticlePool` 0x1C7130, `_DrawParticles` 0x1C72E0, `_SpawnParticles` 0x1C8C00 | both | greatwall.c |
| 21 | Entering intro or replay: 0x26D7D0 (the bone-ground system's reset) | shared | both | shared core (PRAIRIE_PORT.md 8) |
| 22 | Stair dust: listed bones (0x73CCA4) within 0.2 of the ground in areas 1 / 3 / 5 / 7, cooldowns 0xE31090, spray 0x26D870; then 0x26EF50, 0x26DD60, 0x26E5B0 (the shared bone-ground system) | `GreatWall_SpawnBoneGroundParticles` 0x1C96A0 | fight | shared core + greatwall.c |
| 23 | Transition events: on reset stop SEs 0x366-0x369 / 0x36E and 0x26A6E0 0x188-0x18B; in the stairs the jump moves (`IsStageTransitionJumpMove`) and Zack anim 0x1FF / Tina 0x245 -> SE records at bones (by area from 0x737508[SubStageID]); on platforms anim 0x22C0 / 0x22C1 -> record 0x1A5; a stair-fall throw (0x10BA60) -> record 0x1A7, emitters 0x36A-0x36D; at TransitionID 8 a landing (0x1021E0) -> record 0x187, spray and particles over the raised ground's floor-10 cells at y -19.6; replay record bytes +0x4B..+0x4F | `GreatWall_UpdateTransitionEvents` 0x1C9AF0 | fight (+ replay bytes) | greatwall.c, d2s SE interpreter |
| 24 | Lights: the stage modifies ActiveLightDescs / ApplyActiveLight / CommitLights (Ghidra's observed list) | `GreatWall_UpdateAndDraw` tree | both | d2s lights; find the call in the tree first |
| 25 | Blend dest ONE for fighter-attached effects on Great Wall | `FUN_00064170` | fight | d2s (a stage flag) |
| 26 | Ambience and stage SEs (records 390-426) | SE row {18, 24, 24} | both | d2s; **needs the bigger limits** |
| 27 | Footsteps: surface 0 | 0x14A4C0 default | fight | d2s `surf { 0 }` |

`GreatWall_IsSpecialCamOrOddSubStage` 0x1C6930 (true in the special camera states or a
stair area) gates parts of 8, 20 and 22.

## 6. Sound

* Bank `env_LC.wva`, 454,180 bytes: over DOA3's 0x36000 stage SE slot buffers (0x946320
  / 0x97C320). The Ray House / Miyama plan (DOA2U-sized slots about 0x96000; repoint
  0x2D3E90 / 0x2D3E94) covers it.
* 37 records (390-426) and 84 emitters (796-879): `SE_RECS` 8 and `SE_EMS` 12 in d2s.c
  are far too small.
* Stage code starts records 0x187, 0x1A5, 0x1A6 (break), 0x1A7, 0x1A8-0x1AA (stair
  loops) and stops 0x366-0x369 / 0x36E and 0x188-0x18B on a reset (5 #20, #23).

## 7. Wall breaks

| | DOA2U | Port |
|---|---|---|
| Trigger | `ProcessWallSplatAndSlamEffects` 0x107B60: WallSplatState 1, impact pending, no prop hit, wall type 0x1F / 0x20 -> `FUN_0014A380` -> `GreatWall_SelectWallSplatSegment` 0x1C93B0: the segment that spans the fighter (dot product), else the nearest end; stores {fighter, segment} in `GreatWall_PendingBreak` | DOA3's 0xA8B10 +0x62 switch covers only 0x35-0x4D, so the new id needs the **shared "on DOA3 splat" hook** (Ray House, Downtown): a splat on a converted 0x1F wall -> the DOA2U segment it came from (keep that index through the CUT) |
| Break | `GreatWall_ProcessPendingBreak` 0x1C9240: mark the record broken, lower both vertices' y by **1.0** (1.7 -> 0.7, so later hits splat low by height), `GreatWall_StartBreakGroup` 0x1C6EE0, `GreatWall_SpawnParticleBurst` 0x1C7480 along the push (`GreatWall_GetFighterPushDir`), record 0x1A6 at the midpoint | DOA3 walls have no y: **retype the segment's converted pieces from 10 to 0x14** (as Koku An's `panel_wall`); then the effects |
| Mend | `GreatWall_RestoreDataTableRecords` 0x1C7880 at Init | restore the types at each round's start |
| Records | dat section 9: 22 (area 0 x6, 2 x4, 4 x7, 6 x2, 8 x3), 0x16 break groups | load from the converted dat |

## 8. Replays

DOA3 records per-frame state and does not re-run the fight (STAGE_SELECTION_AND_REPLAY.md
5.1; PRAIRIE_PORT.md 7 says otherwise and is wrong there). So:

* `ReplayApplyStageState` 0x9A250 calls `SetupFloorAndWalls` when the tier bytes change.
  With A_TIER kept 0 / 1, the host area must go into the shared snapshot ring
  (STAGE_SELECTION_AND_REPLAY.md 5.4), not be read back from the tier byte. Fix
  `d2s_after_floor` so a replay does not reset the stage (5.2 there).
* Snapshot per frame: the area, the 22 break bits and the pending break (DOA2U record
  +0x44 / +0x45..), the transition-event bytes (+0x4B..+0x4F), the sway phase and the
  flag phases. Particles, dust and debris are cosmetic: clear them on a seek.
* After a break is restored from the snapshot, retype the guest walls too.
* Save the live state at `ReplayBegin` 0x9A060 and restore it after the replay.

## 9. Online

Off, as every imported stage. The net half of `GreatWall_SyncBreakSegments` is not
ported.

## 10. Notes for the shared core / other agents

* **`D2S_AREAS` 2 -> 9** and `D2S_COUNT`; `s_mb`, `s_ground`, `s_floor2u` grow with it.
  `area_follows_tier` is Koku An only; Great Wall needs the host-variable design of
  PRAIRIE_PORT.md 8 (A_TIER 0 / 1).
* **Height scale** (3.3): Great Wall needs 1/256, 1/512 and 1/204.8 as well as 1/1024.
* **Replayer forms:** XORPS, `MOV r32, imm32` + `MOV moffs, r32`, one XMM stored twice.
* **`out_src[8]`**: Great Wall needs 12 sections.
* **SE limits:** `SE_RECS` >= 37, `SE_EMS` >= 84, the bank > 0x36000.
* **Stair rule and tumble:** the stair rule (0xA72A0 hand edit), the airborne fall for
  fighters > 1.0 above the new ground, the 0x6A8210 double switch and the
  `HandleStageFallThrowMoves` tumble belong in d2s, shared with Prairie, Shrine,
  Safari, Suspension Bridge, Opera, Miyama, White Storm and Dragon Hill.
* **Drop offset:** 0xA8420 must return DOA2U's offset (Great Wall 1.0) for imported ids.
* **Fall damage:** 0xA68C0 by DOA2U's `FUN_00101EC0` table per imported id and area.
* **Fall camera:** generalise `nk_fall_camera` to any stage's 0x64A560 rows.
* **Jump anchors:** generalise `nk_jump_anchor` to `GetStageTransitionAnchor`'s values.
* **Fall edges:** generalise `fall_edges` to per-stage, per-area segment lists.
* **Splat hook:** one host hook for "a DOA3 splat on wall w" replacing DOA2U's
  `FUN_0014A380` dispatcher (Great Wall, Ray House, Downtown, Biolab, Safari, Shrine...).
* **The shared bone-ground particle system** (0x26D7D0 / 0x26DD60 / 0x26E5B0 /
  0x26EF50 / 0x26F1D0) and **the lens flare** (0x276910 / 0x2775B0 / 0x276D40 /
  0x276EE0) are used here too.
* **Floor 7:** DOA3's 0xA6980 has DOA2U's floor-7 slam rule, so map DOA2U 7 -> DOA3 7
  where DOA2U uses it as a landing floor (stairs' feet); not 0 as PRAIRIE_PORT.md 3.5
  suggests. Check the danger-level row first.
* **Selection:** the variant array, pools and tier-partner blockers of
  STAGE_SELECTION_AND_REPLAY.md apply.
* **DOA3 id 0x35 is DOATEC HK inside:** do not reuse DOA3 code paths that test 0x35.
* **Open:** what DOA2U's `GetGroundHeight` does with `OtherData`; the raised ground's
  0xD / 0xE walls and floor 10 / 13; DOA3's twin of the anchor table 0x69EED8; whether
  DOA3's characters have tumble / landing moves; the shared StageFx calls 0x26D7C0,
  0x26C980, 0x26CFE0.

## 11. Ghidra changes (DOA2.xbe)

* Renamed: `GreatWall_ApplyGroundArea0`..`8` (0x142C50, 0x142D20, 0x142E00, 0x142EE0,
  0x142FC0, 0x1430A0, 0x143180, 0x143260, 0x143340).
* Typed globals: `g_flGreatWallArea2FallEdges` 0x440D68 (float[16]),
  `g_dwGreatWallArea2FallEdgeSets` 0x440DA8 (dword[8]), `g_flGreatWallArea8MoveBound`
  0x440A78 (float[4]), `g_flGreatWallFallAnchorsT1` 0x43E5D8 (float[8]),
  `g_flGreatWallFallAnchorsT3` 0x43E5F8 (float[16]), `g_flGreatWallFallAnchorsT5`
  0x43E638 (float[16]), `g_flGreatWallFallAnchorsT7` 0x43E678 (float[8]).
* Plates ending "doa3-recomp: <plan>" on the setups and on `GreatWall_UpdateAndDraw`,
  `_Init`, `_Lifecycle`, `_SelectWallSplatSegment`, `_ProcessPendingBreak`,
  `_GetTransitionAnchorPos`, `_LoadParseDataTables`, `_RestoreDataTableRecords`,
  `_UpdateOcclusionFades`, `_UpdateTransitionEvents`, `_SyncBreakSegments`,
  `_SpawnBoneGroundParticles`, `_UpdateSwayObjects`.
* Shared functions (0x105380, 0x143B10, 0x10EBE0, 0x10BEC0, 0x101D60, 0x1441B0,
  0x144660, 0x14B010, 0x101EC0, 0x108200, 0x14A380) were not renamed or re-plated.
