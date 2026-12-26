# Dragon Hill (DOA2 Ultimate) as a DOA3 stage: research notes and port spec

Follows [STAGE_IMPORT_GUIDE.md](STAGE_IMPORT_GUIDE.md). Dragon Hill is two DOA2U stages:

* the **upper tier**, `STAGE_ID_DRAGON_HILL_UPPER` **0x15**, files `PO`: seven areas in one
  dat, chosen by `TransitionID`;
* the **lower tier**, `STAGE_ID_DRAGON_HILL_LOWER` **0x1E**, files `PO2`: one area.

The lower tier is never picked as a stage. It is the upper tier's companion stage. It is
loaded into the second stage slot with the upper tier, and a fighter reaches it only by
falling: `TransitionID` 7 (down the shaft of area 2) or 8 (off the edge of areas 0, 1, 4 or 6).

DOA3 has the same mechanism: two stages loaded in the two stage slots, a tier-partner table,
and a tier switch that DOA3 ported from DOA2U's code (`ApplyStageTierSwitch` 0xA8510 =
DOA2U 0x102DC0, with the same 20-byte transition records). The plan below gives DOA3's
machinery Dragon Hill's data (rule 0: feed DOA3 DOA2U's data rather than reimplementing).
It does not hand-write a second transition system.

**Ported and on Stage Select since 2026-12-24** (the upper tier, singles only as in DOA2U; the
lower tier is reached by falling). The Status section says what runs and what is left out; the
sections after it are the research the port was made from, so their "plan" columns are
history. All addresses are DOA2.xbe unless marked "DOA3"
(Default.xbe). The Ghidra changes made for this document are listed at the end.

## Status

Code: `dragonhill.c` (both tiers), with the shared core (`d2s.c`, `d2s_tiers.c`, `d2s_tumble.c`).

| Step | Upper 0x15 = DOA3 0x62 | Lower 0x1E = DOA3 0x63 |
|---|---|---|
| Files, ground, walls, floor | done: 7 areas, the scale of 256 on the stairs | done (datadvd.afs) |
| Stage Select, art, flyby, reverb, lights, fog, sound | done | done (never on a list) |
| Transitions | done: T1-T6 in place, T7 / T8 to the lower tier; the stairs (T3 / T5) with DOA2U's tumble, cliff throws skip them | arrival by T7 and T8 |
| Wall breaks | done: 7 breakable sections with debris and dust; 10 ropes swing, 2 can break | done: 2 hanging baskets that a falling fighter breaks, with their embers; 7 candle groups a wall hit blows out; a burst of sparks, embers and smoke from a torch when a wall is hit beside it |
| Scenery | done: ropes, links, posts, lamps, smoke, water scrolls, fades, all 27 list callbacks | done: the torches' and hanging baskets' fire with its embers, candles, light glows, light beams, 8 chains, the shaft's bars that fall after T7 |
| Move boundaries, fall damage, fall camera | done | done |
| KO replays | done, also across a fall between the tiers | done |
| Online | off, as the other imported stages | off |

**How the tiers are joined**

* DOA2U indexes the ExtraInfo rows by TransitionID, the shared core by area. T7 and T8 both lead
  to the lower's area 0, so `up_next_area` calls `d2s_trans_row_put(ST, 0, tid)` first. Without
  it DOA3 read row 0 and the fighters stayed on the upper tier.
* **The shaft (area 2) is a passage.** DOA2U's `DetectStageFall` 0x107FD0 ends with a case that DOA3's
  0xA77B0 lacks (0x1081E9): in SubStageID 2 with the faller at y <= -17.5 it calls the switch
  0x102DC0 again, clears the air velocity x / z of the faller (and of the other fighter if in
  a stage fall) and sets the transition phase. Here: `D2STiers.pass` (area 2, -17.5),
  `d2s_pass_through` and the 0xA77B0 override in recomp_manual.c.
* **T7 has its own camera shot** (0x64A560 rows 87 / 88). DOA2U asks for camera state 0x1B again when the
  stage id changes during a transition (0x3C8D0); `d2s_fall_camera` restarts its shot then.

**Left out** (small effects; everything else of section 5 is in):

* upper: the lake's sun glitter (0x201EB0 -> 0x201800 / 0x201B70, 0x202340), the cloth banners' sway (0x2038C0,
  0x1FD5A0), the palm-shadow texture (0x2030F0), the particle pools 0x203E70 / 0x1FE2C0;
* lower: the candle wisps' texture steps, the light flicker of the hanging pieces.

**The hall's fire** (2026-12-24; it was first left out as "wandering particles", which it is not)

| Part | DOA2U | Here |
|---|---|---|
| Flames of 2 torches and 2 hanging baskets | reset 0x2079F0 / 0x20CD20, step 0x20D150 -> 0x20C4A0, 0x20B890; draw 0x20B2A0 / 0x20AC00 | `fires_reset`, `fires_step`, `fires_draw` |
| Embers | 0x208290, 0x20B6B0; a broken basket's 0x20C250; draw 0x2080C0 | `ember_acc`, `ember_emit`, `embers_burst`, `embers_drop`, `embers_draw` |
| Burst: a wall hit within 1.4 of a torch (±2.21, -5.85), 20 frames | 0x20BCA0; flash 0x2094C0, sparks 0x2099A0, smoke 0x209F20; steps 0x209750, 0x209E00, 0x20A410 | `bursts_near` (from `dh2_event`), `burst_go`; `flash_draw`, `sparks_draw`, `smoke2_draw` |
| Splash of the arrival debris | 0x2075F0, draw 0x205B40 | `splash_put`, `splash_draw` |

* The draws are DOA2U's extra effects 1 (0x20C0B0) and 3 (0x20C100). They must be registered with
  `d2s_extra_effect(1 / 3, ..)`, so that DOA3's flush hooks draw them after the scenery.
* Replays: `dh2_replay` b[1] bits 5-6 say that a burst has just started (DOA2U +0x49).
* The pale ball next to a torch is the dragon's pearl, held in its claw: scenery, not a glow.

**Where the fighters land** (2026-12-24)

* T1: `up_landing` is DOA2U's 0x202F90. T2: no stage answer in DOA2U either, but the switch in
  0xF55A0 (0xF57EA): the middle of the shaft, (0, -17.225, 17.4), 0.5 to a side when both
  fall. Shared code: `landing_by_stage`.
* T8's ExtraInfo row {0, 50, 0} has +0x10 set. See the import guide, 23.4: the faller is
  put at (0, 50, 0) and the other fighter moves by as much. Before 2026-12-24 the other fighter
  was sent some 25 to a side.
* **Difference kept:** in the lower tier DOA2U's wall push 0xF63F0 also uses a box of its own
  (0x106880, half sizes 3.0 / 10.0). Here DOA3's push is used (gameplay defers to DOA3).

**Tests** (DOA3_YOZTEST_STAGE=62, `DOA3_D2S_HIT="60,x,z,x2,z2"`: the victim's and the attacker's places):

| Fall | AREA | HIT |
|---|---|---|
| summit panel, T8 | 0 | 60,3.42,-3.8,3.42,-2.8 |
| terrace edge, T1 | 0 | 60,0,3.2,0,2.2 |
| roof edge, T2 then T7 | 1 | 60,-2.1,8.6,-2.1,7.6 |
| roof side, T3 (stairs tumble) then T4 | 1 | 60,5.9,8.4,4.9,8.4 |
| landing right, T8 (two sides) | 4 | 60,8.3,16.4,9.3,16.4 / 60,31.8,9.84,30.8,9.84 |
| landing left, T8 | 6 | 60,-29.2,8.25,-28.2,8.25 |

A wall burst in the hall: the T8 line above and `DOA3_D2S_HIT2=2.2,-4.8,2.2,-3.8`; the log says
"a burst at torch 0".

`DOA3_D2S_HP=1` leaves the falling fighter 1 health, so the landing is the KO and the replay has
the fall in it.

## 1. Identity

| | Upper | Lower |
|---|---|---|
| STAGE_ID | 0x15, 7 areas (`TransitionID` 0-6; `SetupSubStage` 0x144660 sets `SubStageID = TransitionID`) | 0x1E, 1 area |
| Files | `StageFileIDs` 710 / 711 = datahdd.afs (partition 1) **172 / 173**: `stage_PO.xpr` 6,277,120 bytes, `sPO_dat.bin` 187,256 bytes | 775 / 776 = **datadvd.afs** (partition 0) **212 / 213**: `stage_PO2.xpr` 5,965,824 bytes, `sPO2_dat.bin` 131,636 bytes |
| Companion | `CompanionStages` 0x695978[0x15] = 0x1E (loaded with it by `LoadStageAndCompanionStage` 0xC90D0) | 0x695978[0x1E] = 0xFE: it is a companion |
| Ambience bank | 0x693D90[0x15] = file 1375 = datahdd 401 `env_PO.wva`, 611,932 bytes | the same bank (one bank for the pair) |
| Callbacks | `StageDrawFuncTables` 0x6E2F78[0x15] -> 0x75BFE0: `DragonHillUpper_Init` 0x204520, `DragonHillUpper_UpdateAndDraw` 0x204AA0, `DragonHillUpper_Lifecycle` 0x205860 | 0x75FCF0: Init 0x20CEA0, UpdateAndDraw 0x20D1F0, Lifecycle 0x206F60 |
| Code | 0x1FBBE0-0x2059C0, 90 functions reached, ~174 KB decompiled | 0x2059D0-0x20D770, 82 functions reached, ~148 KB |
| Shared code | `DragonHill_InitStageSEs` 0x207130 (both Inits, Training modes only); 0x1FC320 (an object draw both tiers call) | |
| Footsteps | `StageSurfaceSE_DragonHillUpper` 0x1FBBE0: surface 3 in `TransitionID` 1, else 0 | `StageSurfaceSE_None` 0x205A20: 0 |
| Props | none | none |
| Reverb rooms | 50 / slow motion 124 | 59 / 133 |
| Flyby | 0x63FC90 + 0x15 * 8 -> list 0x63FC4C, 1 entry | none (0x63FC90 + 0x1E * 8 = 0) |

### Reachability

| Mode | Upper 0x15 | Lower 0x1E |
|---|---|---|
| Stage Select | row 7 of the select table 0x6E22A4 (row at 0x6E234C: name sprite 0x50042, preview 0x5001B); in span 0 `{0,16}` (singles) and span 2 `{0,21}`; **not** in the Tag/Team span `{16,5}` | no row |
| Random (Versus rotation 0x692BD0, 21 ids) | yes | no |
| Random Tag (`RandomTagStages` 0x692BC8: 9, 0x37, 0x38, 0x33, 0x36) | no | no |
| Story (`StoryModeDefs` 0x692658 + story * 0x54, stages at +6 + k * 12) | fixed stage of story 7 (k = 1), 8 (k = 1), 17 (k = 5); in the filler pool 0x692BA4 | no; a story fight may start in another tier through the story's `StageTransitionID` (FUN_000C7F00) |
| Survival, Time Attack, Training, Watch | through the normal pick (Survival uses Danger Zone, see CYCLOTRON_PORT.md) | no |
| In a fight | | by falling only (T7 / T8); the next round starts where the last one ended (below) |

In DOA3 the lower tier's id needs no select row, no flyby, no random pool entry and no story
entry. It needs a file row, a tier-partner entry (the upper id -> the lower id) and its stage
code.

## 2. The dat and the grounds

### Upper `sPO_dat.bin`

12 top entries (dword[0] = 4 * count doubles as section 0's offset):

| Index | Offset | Contents |
|---|---|---|
| 0 | 0x30 | section 0: locators (`GetStageData(slot, 0)` -> `BuildStageObjectMatrices` 0x2657C0, locator groups) |
| 1 | 0x3DC0 | PVX occluders (`"PVX\0 0100"`) |
| 2-8 | 0x13F40, 0x1671C, 0x191F4, 0x1B1D0, 0x1D468, 0x27680, 0x29918 | the grounds of areas 0-6 (T0-T6), each `{0x18 header: grid, wall vertices, wall definitions, ...}` |
| 9-11 | 0 | empty |

`SetupFloorAndWalls` 0x143B10 picks the upper ground by `TransitionID` (0-5 by case, 6+
default). Grid index is `ix * countZ + iz` (DOA2U 0x145080). Height
= `(cell & 0xFFF) / HeightScaleFactor + refY + 1.0`; floor = `cell >> 12`.

| Area (TID) | DOA2U setup | Section | Cell | Height scale | refY | x | z | Grid | Walls | Floor values |
|---|---|---|---|---|---|---|---|---|---|---|
| 0 summit | 0x140150 | 2 (0x13F40) | 0.5 | 1024 | 0.0 | -17..17.5 | -16.5..16.5 | 70 x 67 | 40: 0x12 x4 (to 2.96), **0x14 x2** (2.96, fall-over), 0x16 x5 (height 0: open edges), 0x1A x17, 0xFE x12 | 0: 280 cells (x -4.5..4, z -4..3.5, h 1.0); 15 elsewhere |
| 1 terrace | 0x140230 | 3 (0x1671C) | 0.5 | 1024 | -12.543 | -17.5..16.5 | -8.5..25 | 69 x 68 | 78: 0x12 x36 (-0.21..1.30 tall), **0x14 x2** (1.30), 0x16 x13 (0.22..1.47), 0xFE x27 | 0: 265 (x -4.5..4, z 4..11.5, h -11.39..-9.83); 15 |
| 2 shaft | 0x140310 | 4 (0x191F4) | 0.375 | 1024 | -69.034 | -10.5..12.375 | 5.25..28.5 | 62 x 63 | 16: 0x1A x4, 0xFE x12, all 49 tall (the drop to the lower tier) | **7**: 575 (x -3..6, z 13.5..21.75, h -68.03); 15 |
| 3 stairs right | 0x1403F0 | 5 (0x1B1D0) | 0.25 | **256** | -29.404 | 7.5..28.5 | 2.25..14.75 | 85 x 51 | 8: 0x10 x4, 0xFE x4 | 0: 1100 (x 8..21.5, z 6..10.75, sloping h -28.1..-18.65: the stairs); **6** x64 (x 21.75..22.5); **7** x1131 (x 22..28, h -28.4); 15 |
| 4 landing right | 0x1404D0 | 6 (0x1D468) | 0.375 | 1024 | -31.602 | -6.375..47.625 | -11.25..38.25 | 145 x 133 | 145: 0x10 x15 (to 1.44), 0x12 x53 (to 3.27), **0x14 x4** (2.68..3.28), 0x17 x13 (1.33..1.79), 0x1A x31, 0x1F x4 (0.6), 0xFE x25 | 0: 1764 (x 7.88..32.62, z 6..19.88); 15 |
| 5 stairs left | 0x1405B0 | 7 (0x27680) | 0.25 | **256** | -29.404 | -28.75..-7.75 | 2.25..14.75 | 85 x 51 | 8 (as area 3) | mirror of area 3: 0 slope (x -22..-8.5); **6** x95 (x -23..-22.25); **7** x1100 (x -28.5..-22.5); 15 |
| 6 landing left | 0x140690 (default) | 8 (0x29918) | 0.375 | 1024 | -29.478 | -43.125..-10.5 | -8.625..24 | 88 x 88 | 74: 0x10 x14, 0x12 x10 (to 2.86), **0x14 x1**, 0x17 x7 (1.53..1.61), 0x1A x16, 0x1F x2 (0.6), 0xFE x24 | 0: 392 (x -29.6..-22.1, z 4.5..11.6); 15 |

### Lower `sPO2_dat.bin`

Sections: 0x10 (section 0: locators), 0xD7B0 (PVX occluders), 0x15F24 (the ground).
`SetupFloorAndWalls` 0x143B10 -> 0x140770.

| Setup | Section | Cell | Scale | refY | x | z | Grid | Walls | Floor |
|---|---|---|---|---|---|---|---|---|---|
| 0x140770 | 2 (0x15F24) | 0.25 | 1024 | 0.624 | -17.25..17.5 | -18.25..17.25 | 140 x 143 | 84: 0x10 x12 (to 0.97), 0x12 x4, 0x1A x23 (to 1.72), **0x1F x26 (0.97..1.72: cut at 1.2)**, 0xFE x19 | 0: 1322 cells (x -5..4.75, z -5.5..4.5: a round arena about 10 m across, h 1.63..1.73); 15 elsewhere |

The tiers line up. Area 2's floor (-68.03) plus T7's offset (69.769) is 1.74, the lower
arena's height. T8 puts the faller at y 50 above the lower arena. The lower tier's fall
whoosh emitters (0x4019 at y 40.95 and 29.03, 0x4012 at 50.55) are on that drop.

### Converter rows (proposed)

Wall maps, as Koku An's (doa2u_stage.c `k_stage`): 0x10 -> 8, 0x12 -> 10, **0x14 -> 0x18**
(DOA3's full splat wall that can give the over-the-wall fall), **0x16 -> 0xE** (open edge:
a fighter knocked through the air passes), 0x17 -> CUT, 0x1F -> CUT, 0x1A -> 0x14,
0xFE kept. Floor: 15 -> 8 (danger floor); 0 kept. 6 / 7 -> 0 for DOA3, because DOA3's 6 is
slippery and 7 is damage. The stair rule reads DOA2U's values through
`doa2u_stage_floor_type`, which keeps them.

LNK sections, upper: the seven grounds (`out_src` -1..-7), and DOA2U's sections 0 and 1 kept for the
stage code, which reads DOA2U section 0 through `GetStageData(slot, 0)`: **9 sections, over
`out_src[8]`**. Area 0's ground at LNK section 0, because DOA3's `SetupFloorAndWalls` reads
section 0. `doa2u_stage_area_section` finds the others by search. Lower: `{-1, 1, 0}` or as
the ported code wants it.

## 3. Transitions (the upper tier's seven areas and the fall to the lower)

### DOA2U's data

`TransitionDefinitions` 0x6A7E98: 12-byte rows `{StageId, TransitionType, ExtraInfo *, float
drop}`. `ExtraInfo` is 20 bytes per TransitionID: `{Vector3 PlayerPosition, u16 Rotation,
bool LoadsOtherStage, byte TransitionType, bool f10}`.

* **Row 13: stage 0x15, type 0, ExtraInfo 0x6A7C20.** T0-T6 are all zero: no move and no
  other stage (an area change in place). **T7**: position (0, -69.769, 17.4),
  LoadsOtherStage 1: the fighters are moved by minus the position into the lower stage's
  space. **T8**: position (0, 50, 0), LoadsOtherStage 1, f10 = 1: the faller is put at
  (0, 50, 0) of the lower stage and the other fighter moved by the same delta (the
  else-branch of FUN_00102DC0).
* **Row 14: stage 0x1E, type 1, ExtraInfo 0x6A7CD8.** T0 (-5, -14, -9) rotation 0xC000;
  T1 (-5, -18.5, -9) 0xC000; T2 (-2.9, -27.3, 1.5); T3-T8 (-23.8, -39.5, 7.5). All have
  LoadsOtherStage 1. These are the positions read when the lower stage is current.
  Confirm in game when they apply; DOA3's 0xA8370 handles type 1 the same way.

### The next TransitionID

`GetNextTransitionID` 0x1441B0, case 0x15 / 0x1E -> `StageTransition_SelectByFighterZone`
0x203170, from the faller's x, z:

| Current area | Rule | Next |
|---|---|---|
| 0 (summit) | z >= -2 | **T1** (down to the terrace) |
| 0 | else | **T8** (off the cliff to the lower tier) |
| 1 (terrace) | outside the box (x <= -4.5 or x >= 3.8 or z >= 3.6), x <= 0 and (x + 5.845) * -0.845 - (z - 13.055) * 0.862 >= 0 | **T5** (left stairs) |
| 1 | outside the box, x > 0 and (x - 4.848) * 0.657 - (z - 12.187) * 0.529 >= 0 | **T3** (right stairs) |
| 1 | outside the box, else | **T2** (the shaft) |
| 1 | inside the box | T8 |
| 2 (shaft) | | **T7** (down the shaft to the lower tier) |
| 3 (stairs right) | | **T4** (right landing) |
| 5 (stairs left) | | **T6** (left landing) |
| 4, 6, other | | **T8** |

Other DOA2U pieces:

* `IsStairTransition` 0x101D60: Dragon Hill upper T3 and T5 are stairs.
* `DetectStageFall` 0x107FD0: special case, upper in SubStageID 2 with the faller's y <=
  -17.5. In the shaft the fall is started on the way down, without waiting for a landing at
  -68.
* `IsStageFallOverWallAllowed` 0x101B80: 0x15 always (WallSplatState 4 over a 0x14 wall,
  `IsFallOverWallType` 0x102480, starts the fall). The lower 0x1E is not in the list.
* `HandleStageFallThrowMoves` 0x10EBE0 (rows `g_awStageFallThrowMoves`, 0xE u16 each, up to
  0x441B38: `{fighter, ?, throw move, fall move, landing move, landing move 2, ..., float at
  +20 = probe distance}`). On the throw move, once `StageInteractionEnabled` is set, the pair
  goes to the fall move. On the fall move, the ground ahead and behind is sampled; on floor
  6 / 7 the pair goes to the landing move (landing 2 on White Storm upper only, FUN_00101E80).
  On the landing move, if `IsStairTransition` (Dragon Hill upper in area 3 or 5) and **both**
  fighters stand on floor 6 / 7, FUN_00102DC0 runs: the stage-fall throw that carries both
  fighters down the stairs to area 4 / 6.
* Fall camera. `ProcessStageTransitionCamera` 0x33780: the upper tier uses the flag
  SubStageID < 3; the replay camera state is 8 except on the upper tier.
  `SelectCameraStateForBattlePhase` 0x3C8D0 via FUN_0002F2E0: a stage-fall throw in area 4
  asks for camera script **0x7D**, in area 6 **0x7E**. FUN_0002F770: on the lower tier the
  camera vectors are copied; in a replay, state 8. The transition shots (0x64A560, 20-byte
  rows `{shot, keyframes, stage, TransitionID, end}`) are: upper T1 0x649D80, T4 0x64A2C0,
  T6 0x64A320, and lower T7 0x649DE0. Each has one keyframe, and there is a row in each group
  (end 4 and end 0x11).
* Fall damage, FUN_00101EC0 (from `GetDamageToApply` 0x10CFB6 / `ApplyDamageToFighters`
  0x115B31): upper T1 / T4 / T6 = **40**, T3 / T5 = **30**, others (T0, T2) = 20. Lower:
  T7 = **70**, else **60**.
* The other fighter's jump (FUN_001022D0 from `StartStageTransitionJump` 0x102D28): move 0x34
  on Dragon Hill (0x33 elsewhere). The jump's SE comes from the stage code (0x202550, 0x20A960).
* `PredictStageFallLanding` (FUN_00106880 from 0xF65AD / 0xF6692): on the lower tier a box
  clamp (half extents `DAT_006A834C` x, `DAT_006A8354` z; directions 0x6A8078) replaces
  `FindNearestWallForFighter`.
* FUN_0014AF60 -> FUN_00202F90: the nearest transition point on the upper tier (constants
  3.8, 4.5, 6.0, 8.726).
* The switch itself: FUN_00102DC0 (`GetTransitionData` 0x100E50; LoadsOtherStage ->
  `WaitUntilCompanionStagesLoaded` 0xC91E0, `CurrentStageSlot ^= 1`; rebases the fighters,
  `AirTargetPositions` and the camera).

### Rounds and replays

* Carry-over. FUN_000C7F00 (per fight, from 0xCD850 / 0xCE050 / `LoadRequiredFiles`) sets
  `TransitionID` 0 (or the story's `StageTransitionID`) and `PreviousTransitionID` 0xFF, and
  keeps `CurrentStageSlot`. FUN_000C99E0 (next-round placement, from 0xCE5B0 /
  `BattleStateUpdate`) starts from the fighters' midpoint; Dragon Hill upper and Prairie skip
  the 2/3 scale. **In DOA2U a round continues in the area and tier where the last one ended.**
  DOA3's `ResetTierForRound` 0x76DD0 puts the upper slot back each round. The difference
  must be decided: follow DOA2U with an override of 0x76DD0 for the Dragon Hill pair, or keep
  DOA3's rule.
* Replay. FUN_000E6AF0 restores the slot (record byte 0, low nibble),
  `StageTransitionPhase` (byte 0, high nibble), `TransitionID` (+2) and `PreviousTransitionID`
  (+3), and re-inits the collision on a change. DOA3's `ReplayApplyStageState` 0x9A250 already
  restores record +0's slot. The area byte 0xC59863 must be restored as well, if DOA3 does
  not do it already. FUN_00100310 syncs slot and TID online (off).

### Mapping onto DOA3's multi-tier machinery

DOA3 ported the same code:

| DOA2U | DOA3 | What Dragon Hill needs |
|---|---|---|
| `TransitionDefinitions` 0x6A7E98, `GetTransitionData` 0x100E50, `FindStageTransitionDefinition` 0x100ED0 | table **0x21FC58** (same 12-byte rows, first id 0x34, 0xFF end; rows for 0x34, 0x36, 0x40, 0x35, 0x3C, 0x39, 0x3F, ...), FUN_000A8370 (reads `ExtraInfo + tier * 0x14`; byte +0x10 set -> FUN_001197F0 computes the position, as DOA2U's f10), `FindStageTransitionDefinition` 0xA8420 | two rows: the upper id (type 0, a copy of 0x6A7C20's 9 records) and the lower id (type 1, 0x6A7CD8's). The table ends at the 0xFF row and both readers use the literal 0x21FC58: relocate the table (R) or override the lookup (O), guide 9 |
| `GetNextTransitionID` 0x1441B0 | **FUN_000DBCC0** (switch on `StageBank[StageBankIndex]`: Lorelei FUN_00104760 by zone, DOATEC HK inside, Lost World, Beach / Aqua toggle, Azuchi; default 0; then FUN_000A8460) | a case for the upper id: a port of 0x203170 (table above). For the lower id: DOA2U also goes through 0x203170 (result 8). It must keep the tier from going back up |
| FUN_00102DC0 (the switch) | `ApplyStageTierSwitch` **0xA8510** (comment: DOA2U 0x102DC0) | nothing new: with the rows above, T1-T6 are area changes in place (zero records; `SetupFloorAndWalls` -> `d2s_after_floor` picks the area from 0xC59863 if `area_follows_tier` is true for Dragon Hill upper: area = min(TID, 6)), and T7 / T8 do `WaitForTierPartnerLoad` 0x7D4F0 and `StageBankIndex ^= 1` |
| `CompanionStages` 0x695978, `LoadStageAndCompanionStage` 0xC90D0, `WaitUntilCompanionStagesLoaded` 0xC91E0 | `g_abStageTierPartner` **0x2FF818** (0x4E bytes, needs relocation for ids >= 0x4E: STAGE_SELECTION_AND_REPLAY.md 6.2), `AssignStageToSlots` 0x7CBA0, `IsTierPartnerLoaded` 0x7D660 | partner[upper] = lower; the lower's file row; the loader then puts the lower into the second slot as for DOA3's own pairs (0x34/0x42, 0x35/0x3C, 0x36/0x40, 0x3F/0x43, 0x49/0x4D) |
| `DetectStageFall` 0x107FD0 | `DetectStageFall` 0xA77B0 | the shaft's early fall (area 2, y <= -17.5): `D2STiers.pass`, the 0xA77B0 override (Status) |
| `IsStageFallOverWallAllowed` 0x101B80, `IsFallOverWallType` 0x102480 | 0xABAE0 / 0xABB80 (hits), 0xABB40 (wall throws), `ClassifyWallSplatOnWallHit` 0xA8EC0 (0xC, 0xD, 0x18) | approve the upper id in 0xABAE0 / 0xABB40, as done for Koku An's 0x57 |
| `StartWallSplatReactions` 0x107550 | `StartWallSplatReactions` **0xA7990** (per DOA3 id; Lorelei's branch, row 1) | run the upper id as Lorelei's branch (Koku An's approach: row 2 in row 1's place, if Dragon Hill's DOA2U row differs; check 0x107550's 0x15 case) |
| low / full split by height | `IsFullWallSplatType` **0xAB240** (0x14 / 0x15 low, 0xA full) | nothing: the converter's CUT does it |
| `HandleStageFallThrowMoves` 0x10EBE0 | DOA3's counterpart not located in this research (`CheckStageFallThrowRequirement` 0xA96A0 is the requirement test) | the stairs rule (areas 3 / 5, both fighters on DOA2U floor 6 / 7 -> transition). Port it as a d2s hook reading `doa2u_stage_floor_type` if DOA3 has no stair rule; DOA2U's throw table holds DOA2U move numbers, so use DOA3's own stage-fall throws if it has them |
| FUN_00101EC0 (damage) | `GetFallDamageForPlayer` **0xA68C0** (switch on the stage bank; default 20) | a case per id: upper T1/T4/T6 40, T3/T5 30, else 20; lower T7 70, else 60 |
| the transition camera (0x33780, 0x3C8D0, shots 0x64A560, scripts 0x7D / 0x7E) | state 6 (0x21DD0), asked at the tier change by 0x244C0 | Koku An's `nk_fall_camera` approach: DOA2U's shots read from DOA2.xbe for T1 / T4 / T6 / T7. For T8 DOA2U has no shot; it uses DOA3's own |
| `StartStageTransitionJump`, FUN_001022D0 (move 0x34) | 0xA6F80, `AimStageTransitionJump` 0xA2AF0, `PredictStageFallLanding` 0xA1F00 | DOA3's own jump; the lower tier's box clamp (FUN_00106880) only if DOA3's prediction lands outside the arena |
| `ResetTierForRound`: none (DOA2U keeps the tier) | 0x76DD0 | the decision above |
| the move boundaries (0x105380, by SubStageID) | `0xAA8C0` via `d2s_move_bounds` / `move_bounds_src` | sets for areas 0, 1, 4, 6 (section 5) |

Koku An's port (kokuan.c, KOKUAN_PORT.md) did the same for two areas of one stage: DOA3's
own fall, an override of 0xA8510 (`nk_tier_switch`) to switch ground with `d2s_set_area`,
and DOA2U's camera shots. For Dragon Hill's upper areas, **a row in 0x21FC58 may make the
override unnecessary**. DOA2U's records for T1-T6 are zero and the area is the TID, so
DOA3's 0xA8510 and `d2s_after_floor` with `area_follows_tier` do the whole switch. Try that first;
fall back to Koku An's override only if DOA3's type-0 path does something the zero records
don't cover. T7 / T8 are DOA3's own two-slot switch.

## 4. Sound

| | Upper | Lower |
|---|---|---|
| SE row | `{8, 12, 12}`: records **150-177 (28)**, emitters **206-239 (34)**; emitters 209-214 are view 1 (camera-relative) | `{8, 15, 15}`: records **199-206 (8)**, emitters **278-306 (29)**; 282-289 view 1; 290 0x4012 at y 50.55, 0x4019 at y 40.95 / 29.03 (the T8 drop) |
| Bank | env_PO.wva (shared) | same |
| Used records | 172 (0xAC) a fighter starts its stage fall (0x1FD0E0; not in areas 3 / 5); 173 (0xAD) a section breaks; 174 (0xAE) a rope swings; 175 (0xAF) a rope breaks; 176 / 177 (0xB0 / 0xB1) the other fighter's jump (T1 or not) | 200 splash; 201 (0xC9) a hanging piece lands; 202 (0xCA) arrival debris; 203 / 204 the hanging pieces; 205 (0xCD) arrival (once, when `PreviousTransitionID` != -1); `DAT_007610D8` the other fighter's jump |
| Stopped emitters | 0xE7-0xEC (231-236): 0xE8 sections, 0xE9 ropes, 0xEA rope debris, 0xEB / 0xEC jump | 0x122 / 0x123 (arrival), `DAT_007610DC`, 0x138-0x13F (FUN_0020D5E0, not reached) |

Shared-core limits: `SE_BANK_MAX` 0x36000 < 611,932 (DOA2U's slots are about 0x96040);
d2s.c `SE_RECS` 8 < 28, `SE_EMS` 12 < 34; `se_tables_load` rejects emitters with view != 0
(Dragon Hill has camera-relative ones) or an SE high byte other than 0x40. Both tiers are
in the two slots at once with one bank. Check that d2s keeps one bank for the pair and loads
each tier's own records and emitters by slot.

## 5. Effect inventory

DOA2U's StageFx engine runs both tiers (DOWNTOWN_PORT.md section 8): fade tables `0x2647B0`
/ `0x2677D0`, pass draw `0x266E50`, list interpreter `0x265490`, instanced draws `0x267590` /
`0x267390`, locator groups (`FUN_00264B70` count, 0x264AE0 record,
`BuildStageObjectMatrices` 0x2657C0), SE helpers 0x266850 / 0x2668E0 / 0x26A6E0 /
`StopStageSE` 0x26A7B0, wind FUN_0026BB80, UV scroll FUN_00286620. The upper tier also uses
the lens flare (0x276910 / 0x2775B0 / 0x276EE0) and, through FUN_00064170, blend ONE (MIYAMA_PORT.md).
Visual identity is given where it is certain; "to confirm" marks the rest.

### Upper tier, `DragonHillUpper_UpdateAndDraw` 0x204AA0

| Effect | DOA2U | When | Plan |
|---|---|---|---|
| Init | 0x204520: render flags on many objects (0x135-0x138 with FUN_00286540 / 0x286330 and the 256 x 256 texture E38994, registered in Lifecycle at the slot's buffer + 0x2E000), fade table `0x2647B0(1, 0x75C650, 0x28, 0x75CF10, 0x10, 0)` (40 fades), lens flare `0x276910(0)`, `InStageFall` copies; Training: stop 0xE7-0xEC, reset 0x96 / 0xAC / 0xB0 / 0xB1, `DragonHill_InitStageSEs` | Init | port |
| Lifecycle | 0x205860: `BuildStageObjectMatrices`, scratch allocations, the render-target texture | load | port |
| 11 moving objects | 0x75F430; FUN_001FD230 (motion: random, sine) / 0x1FD450 (draw via `StageFx_DrawPropObject`) | always | port; identity to confirm (birds / banners) |
| Lens flare | 0x2775B0(0x75CFA0) occlusion, sun position 0x75CFA4 | always | shared lens flare (MIYAMA / Downtown notes) |
| Particle systems | 0x203E70 (emitters 0x1FE050 and 0x1FDDF0 at 0x75D304 / 0x75D31C), 0x1FE2C0, 0x1FE780 (-> 0x1FE460) | when not frozen | port; probably the waterfall spray and mist (to confirm) |
| Fighter-near particles | 0x1FF430, 0x1FF660 (around fighter E38918, by eye distance) | always | port (to confirm: leaves or spray) |
| Debris motion | 0x1FC290 -> FUN_001FBDA0(E389F8, 58 pieces, groups 0x75DBC8 x14, per k) | always | port |
| Breakable sections | **0x204140**: a fighter with **WallSplatState 4** (over the wall) within 4.0 of one of 7 records (0x75F598 x4, 0x75F638 x3, 0x28 bytes, TID at +2; filled at load) breaks it: FUN_00200330 (rumble 0x2B6), debris set A (0x1FFB10: 49 pieces, 20 groups 0x75DFD8, SE 0xAD) or B (0x1FFE80: 93 pieces, 56 groups 0x75E198); reset 0x2003B0 (stop 0xE8) / 0x200300; replay +0x44 bits 18-21 | an over-the-wall fall through a fence | port; the trigger is DOA3's WallSplatState 4 at the fall-over wall (the same signal Koku An's panels use) |
| Ropes (10 sections, 0x30 each at E38908; groups per TID in 0x75F6B0: TID 1 x2, TID 4 x4, TID 6 x2) | **0x200570**: wind FUN_0026BB80; in area 1 a fighter with WallSplatState 1 near a rope (0.6, FUN_00200470) swings it (FUN_001FC720: random sway up to 0.9, 60 frames, SE 0xAE); replay +0x44 bits 6-15 | wall hits | port |
| Rope wall event | **0x200530** (from FUN_0014A380, the stage wall event of `ProcessWallSplatAndSlamEffects` 0x107B60): areas 4 and 6, a rope within 0.6 swings | wall splat / slam | needs the shared d2s wall-event hook (Downtown / Miyama note) |
| Rope break | **0x2012D0**: in area 1, WallSplatState 3 (full splat) near rope 0 or 2 (0x4443D0), unless the other fighter is Tengu in move 0x137: FUN_00200F80 breaks it (SE 0xAF, rumble 0x88B, pieces along the rope); replay +0x44 bits 16-17 | full splat | port |
| Rope pieces | 0x201460 (gravity 0.00375; stop 0xEA) | after a break | port |
| Far objects | 0x201EB0 -> 0x201800 / 0x201B70 (camera-relative, sun angle) | always | port (to confirm: clouds / birds) |
| Transition jump SE | 0x202550: `IsStageTransitionJumpMove` -> record 0x75F6E0[TID != 1] (0xB0 / 0xB1) at bone 0x75F6E8; replay +0x47; stop 0xEB / 0xEC | the other fighter's jump | port |
| Fall SE | 0x1FD0E0: `InStageFall` turned on (not areas 3 / 5) -> record 0xAC at the fighter, follows it | each fall | port |
| UV scrolls | 17 calls of FUN_00286620 on objects at +0x4B0, +0x4A8, +0x4AC, +0x430, +0x438, +0x14, +0x20, +0x18, +0x24, +0x1C, +0x28, +0x2C, +0x30, +0x434, +0x43C, +0x440, +0x444 | always | port (water / waterfalls) |
| Fades | 0x2677D0 on 0x75C650 (40); forced to 1 in camera 3 with scripts 0x2C-0x2F, or camera 6 / 0x1B | always | port (shared StageFx) |
| Draws | instanced 0x267590 / 0x267390 (lists 0x75EF44...: objects 0x10, 0x11, 0x80, 0x16, 0x69, 0x6A, 0xCE, 0xE0, 0xCC, 0xCD, 0x15; extra 0x15 in TID 5 / 6); objects by area (TID 6; 4; 3 / 4 env-mapped objects at +0x4D4..+0x4E0 at 0.65 via FUN_002665F0 with texture E38994) | by area | port |
| StageFx list callbacks | 0x2027C0, 0x202820, 0x202880, 0x2028E0, 0x202940, 0x2029A0, 0x202A50, 0x202D20, 0x2034A0, 0x1FFD00, 0x200B90 (data at 0x75C10C-0x75C640) | per list | port |
| Extra effects | slot 0 stub, 1 = 0x2043A0, 3 = 0x1FD000 (lights), 5 = 0x1FD060 (fence) | per pass | port; slot 5 is not `ApplyStageGlow` here |

### Lower tier, UpdateAndDraw 0x20D1F0

Order per frame:

| Effect | DOA2U | When | Plan |
|---|---|---|---|
| Init | 0x20CEA0: `StageSlot_InitDownsampleTarget {4, 4, 0.1315, 1.0, DAT_0087D0BC}`; fade table `0x2647B0(1, 0x75FF70, 14, 0xE38EE0, 1, 0)`; render flags 0xD5-0xD9; resets; `StopStageSE(1, DAT_007610DC)`; Training: `DragonHill_InitStageSEs` | Init | port |
| Lifecycle | 0x206F60: allocations 0x2000, 0x640, group 0x67, 0xF00, 0x16000, 0x8000, 0xD20, 0x2580, 0xA28; post-fx shaders | load | port |
| Stage space | 0x2070A0: E38F30 = World * T(0, 1, 0), camera rotation E38E60, eye direction; `SaveActiveLights` E39048; flag E38F74 in camera 6 / 0x1B (the fall camera) | always | port |
| Arrival | 0x20AFD0 / **0x2072D0**: after T7 (E38ECC), not in a replay, fighters not both above y 50.5: 44 debris pieces (locator groups 0x760330) fall (-0.14..-0.22, gravity 0.00375), rumble 0x886, SE 0xCA; pieces below y -48.8 bounce (-0.21) and splash (FUN_002075F0 at y -49.8, SE 200 once); reset 0x2074A0 (stop 0x122 / 0x123); replay +0x46 | arrival by T7 | port |
| Drifting particles | 0x207810: 50 particles, alpha 0..0.4 by eye distance | always | port |
| Hanging pieces | **0x20C820**: two pieces that break when the lowest fighter's y (20..10000) passes their threshold (0x760E04 + k * 0x60): FUN_0020C5D0 (rumble 0x887, SE 204 / 203 at 0x760DB0 + k * 0x60), debris of 8 locator groups 0x5F-0x66 (0x760560), gravity 0.02, bounce at y 0.7, SE 0xC9 once; replay +0x44 / +0x45 | a fighter falling past (T8) | port |
| Wind sway | 0x205DB0: locator group 0x67 pairs, FUN_0026BB80 | always | port |
| Debris | 0x2063E0: 80 pieces, gravity 0.00375, landing y 0.7 | | port |
| Wandering particles | 0x20B890: 2048 particles, 15-frame fade, spawned by 0x20CD20 (300 at each of 2 locators 0x760554 + 0x20 / 0x30), refreshed by 0x208290 | always | port (point sprites, as Koku An's snow) |
| Flames | 0x2085F0 -> 0x208370 (flicker, scale 1..1.1, 10-16 frames); **0x208A20**: 7 brazier groups (0x760F0C, stride 0x38), states 0 -> 1 -> 2 -> 3 over 32 / 7 / 7 frames; replay +0x48 bits | always, and on a hit | port |
| Lower wall event | **FUN_0020C090** (from FUN_0014A380): FUN_00208980 flares a brazier within 1.2 of the hit (7 points 0x760F04, FUN_00206940(k)); FUN_0020BCA0: within 1.4 of 2 points (±2.21, -5.85; 0x7610B8) -> timer 0x7610C4 (20 frames) and bursts FUN_002094C0 (70 particles at y + 1.95), FUN_002099A0 (300 at y 3.4), FUN_00209F20 (50 at y 2.3, SE parameter 0x760D72) | wall splat / slam | port; needs the shared wall-event hook |
| Burst updates | 0x20BD70 (timers; replay +0x49), 0x209750, 0x209E00, 0x20A410 | | port |
| Transition jump SE | 0x20A960: `IsStageTransitionJumpMove` 0x102190 -> record `DAT_007610D8` at the fighter's bones; replay +0x47 | jump | port |
| Misc | 0x20D150 -> 0x20C4A0 x4; 0x20AE50 (FUN_0014B400 floor test, fade flags 0x75FFA4) | | port |
| Arrival SE | record 0xCD (205) once when `PreviousTransitionID` != -1, not in a cutscene, E38F8C > 0 | arrival | port |
| Fades and draws | 0x2677D0 (14 at 0x75FF70; opaque in camera 6 / 0x1B); 0x266E50(1); lists 0x75FCFC (skipped in the fall camera), 0x75FD18, 0x20ACE0 (lights), 0x75FD40, 0x20AE10, 0x75FD48, the lights again, 0x75FD60 or 0x75FD50 (E38ECC: arrived by T7); FUN_00206EC0 instanced (objects 0xA0 x6, 0xA1, 0xA5, 0x97, 0xC2, 0xC3, 0xEC); 0x206720, 0x207D40, 0x206540, 0x2074E0, 0x205C50; frame counter E38F8C | always | port |
| Extra effects | 0 = 0x2059D0, 1 = 0x20C0B0, 3 = 0x20C100, 5 = 0x2059F0 (`ApplyStageGlow` 0x276830 unless +0x88 && FUN_0006A7E0) | per pass | port; glow is the shared post effect |
| Not reached | FUN_0020D590 (FUN_000622F0 by SubStageID), FUN_0020D5E0 (stops 0x138-0x13F), FUN_0020D660 (chain objects, `InitStageChainObjects` 0x263EC0 family) | never from Dragon Hill's tables | leave out; note for the chain-object port (MIYAMA_PORT.md says "Dragon Hill 0x20D660 uses it": it is in Dragon Hill's code range but unreached) |

### Interaction survey (guide 11.1)

| Rule | DOA2U | DOA3 | Plan |
|---|---|---|---|
| Over-the-wall fall on 0x14 walls (areas 0, 1, 4, 6) | 0x101B80 (0x15), 0x102480 | 0xABAE0 / 0xABB40 / 0xABB80, 0xA8EC0, 0xA7990 | approve the upper id; walls 0x14 -> 0x18 |
| Open edges 0x16 (areas 0, 1) | pass-through (`ClassifyWallSplatOnWallHit` 0x103E30 with FUN_001025D0) | 0xE (0xA8EC0 with FUN_000A6D90) | 0x16 -> 0xE |
| Danger floor (15) -> stage fall | `CollideWithStages` 0xEA080, `DetectStageFall` 0x107FD0 | 0x93210 -> Player +0x51, `DetectStageFall` 0xA77B0 | floor 15 -> 8 |
| Shaft early fall (area 2, y <= -17.5) | 0x107FD0 | 0xA77B0 | done: `D2STiers.pass` |
| Stairs (areas 3 / 5, floors 6 / 7) | 0x10EBE0, 0x101D60 | to locate | d2s hook |
| Wall events | FUN_0014A380 -> 0x200530 / 0x20C090 | none | shared d2s wall-event hook on DOA3's splat (0xA8B10 / 0xA7990) |
| Fall damage | FUN_00101EC0 | 0xA68C0 | cases |
| Move boundaries | 0x105380 by SubStageID | 0xAA8C0 | `move_bounds_src` |
| Next area | 0x203170 | 0xDBCC0 | case |

## 6. Danger zones and boundaries

`QueryStageBoundaryAndDangerWalls` 0x105380 has **no Dragon Hill case in its falling (type
0x19) branch**. Its move-dependent (type 0x11) branch has the upper tier by SubStageID
(= TransitionID):

| Area | Set | Segments |
|---|---|---|
| 0 | 0x440AA0 | 1: points 0x440A90, (-5.503, -3.326)-(5.509, -2.97) |
| 1 | 0x440AB8 | 1: (-5.5, 5.632)-(5.4, 5.632) |
| 4 | 0x440AF0 | 2: (9.815, 20.907)-(9.815, 12.097); (31.322, 5.131), (31.322, 13.01), (30.497, 15.078), (30.497, 20.907) |
| 6 | 0x440B30 | 2: (-30.656, 4.894)-(-21.999, 4.894); (-30.292, 10.243), (-28.79, 10.366), (-28.861, 6.259), (-30.315, 6.168) |

These go to DOA3's own rule 0xAA8C0 through `d2s_move_bounds` / `move_bounds_src`, by area.
The lower tier has no case. There is no damage or water floor on either tier. Floor 15 is
outside (DOA3 8). Floors 6 / 7 in areas 3 / 5 are the stair bottoms, and 7 in area 2 is the
shaft's floor. Those are transition floors, not damage.

## 7. Replays

| Tier | Record bytes | Owner |
|---|---|---|
| upper | +0x40, +0x44 (bits 6-15 rope swings, 16-17 broken rope, 18-21 broken section), +0x47 (jump SE, 2 bits a fighter), +0x48 | 0x200570, 0x2012D0, 0x201460, 0x201EB0, 0x202550, 0x2040E0, 0x204140 |
| lower | +0x44 / +0x45 (hanging pieces), +0x46 (arrival), +0x47 (jump SE), +0x48 (braziers), +0x49 (bursts) | 0x20C820, 0x20AFD0, 0x20A960, 0x208A20, 0x20BD70 |
| engine | byte 0 slot + phase, +2 TID, +3 previous TID (FUN_000E6AF0) | DOA3 0x9A250 + the tier byte |

Rule 10: record and play back the same bytes in DOA3's replay record (or a host-side side
record), as the other ports do.

## 8. Notes for the shared core and other agents

* **Archive.** The lower tier's files are in datadvd.afs. The d2s archive code reads only
  datahdd.afs (`DOA2U_HDD_*`).
* **Ground.** `replay_ground` reads HeightScaleFactor (field 1), but its height formula, and
  `ground_y` / the 1.2 cut, divide by 1024. Areas 3 and 5 use **256**, and their heights
  span ~9.5 m: more than the 4 m a 12-bit cell holds at /1024. DOA3's samplers (FUN_000DBFF0,
  FUN_000DC0E0, FUN_000DBE20) and its setups (e.g. FUN_000DA4F0) have no scale field, so
  these two areas need a per-area scale in a hook on the samplers. Another option is a
  re-encoding with a per-area refY, but the range does not fit.
* **Areas and sections.** `D2S_AREAS` >= 7, `out_src` >= 9, `D2S_COUNT` for two new
  stages. `area_follows_tier` must include Dragon Hill upper.
* **Two-slot imported stages.** Both tiers are d2s stages in the two slots at once.
  `d2s_current()` must answer by `StageBank[StageBankIndex]`; the stage tables (`k_g`,
  `k_stage`) need both ids; Init / reset bookkeeping is per slot.
* **Tier tables.** The partner table 0x2FF818 needs relocation (ids >= 0x4E) and the transition table
  0x21FC58 needs relocation or an override (readers 0xA8370, 0xA8420). Next-area case in 0xDBCC0,
  fall damage case in 0xA68C0, fall-over approval in 0xABAE0 / 0xABB40, splat reaction
  branch in 0xA7990.
* **Round carry-over.** DOA2U keeps the tier and area between rounds; DOA3's 0x76DD0 resets.
  The user decides.
* **Sound.** `SE_BANK_MAX`, `SE_RECS` >= 28, `SE_EMS` >= 34, view-1 (camera-relative) emitters,
  one bank for a tier pair.
* **StageFx engine** (d2s_fx), the lens flare, `ApplyStageGlow` (lower slot 5), efc0.xpr
  objects (lower FUN_00205AC0 sets render flags on efc objects listed at 0x760540), blend
  ONE (FUN_00064170 on the upper tier).
* **Wall-event hook** (FUN_0014A380 -> stage function) on DOA3's splat / slam: needed by
  both tiers (and by Downtown / Miyama).
* **Shared DOA2U functions read here but not renamed** (plates left to their owners):
  0x105380 (Dragon Hill upper's move sets above), 0x143B10 (the ground setups above),
  0x1441B0, 0x107FD0, 0x101D60, 0x101EC0 (fall damage by stage and TID), 0x102DC0,
  0x10EBE0, 0x33780, 0x3C8D0, 0xC7F00, 0xC99E0, 0xE6AF0, 0x14A380, 0x14AF60, 0x106880.
* **DOA2U's chain objects** FUN_0020D660 is in Dragon Hill lower's code range but is not
  reached from its tables.

## 9. Plan (when this is implemented)

1. Ids, file rows (upper datahdd 172 / 173, lower datadvd 212 / 213), T: names, the partner
   entry, the transition rows (0x6A7C20 / 0x6A7CD8 copied as they are).
2. Converter: 7 + 1 grounds, wall and floor maps above, the height-scale support.
3. Select row (upper only), art, flyby, reverb by tier, lights and fog by tier.
4. Bank and SE tables (after the shared limits are raised).
5. Tier machinery: 0xDBCC0 case (port of 0x203170), 0xA68C0 cases, fall-over approval,
   0xA7990 branch, the stairs hook, the shaft's early fall, the camera shots, the round
   rule. Test each transition T1-T8 with a forced-area switch, as Koku An's `DOA3_NK_*`.
6. dragonhill.c: both tiers' effect inventories, the wall-event hook, replays.

## Ghidra changes (DOA2.xbe)

Functions renamed, with plates ending "doa3-recomp: <plan>":

| Address | Name |
|---|---|
| 0x140150 .. 0x140690 | `CreateGround_DragonHillUpperArea0` .. `CreateGround_DragonHillUpperArea6` |
| 0x140770 | `CreateGround_DragonHillLower` |
| 0x1FC720 | `SwingDragonHillRope` |
| 0x200470 | `FindDragonHillRopeNear` |
| 0x200530 | `HandleDragonHillUpperWallEvent` |
| 0x200570 | `ProcessDragonHillRopes` |
| 0x200F80 | `BreakDragonHillRope` |
| 0x2012D0 | `DetectDragonHillRopeSnap` |
| 0x204140 | `ProcessDragonHillBreakableSections` |
| 0x1FC2D0 | `FindDragonHillBrokenSection` |
| 0x200330 | `BreakDragonHillSection` |
| 0x1FD0E0 | `PlayDragonHillFallSE` |
| 0x202550 | `PlayDragonHillUpperJumpSE` |
| 0x202F90 | `FindNearestDragonHillTransitionPoint` |
| 0x20C090 | `HandleDragonHillLowerWallEvent` |
| 0x208980 | `FlareDragonHillBrazierNearHit` |
| 0x20BCA0 | `TriggerDragonHillLowerBursts` |
| 0x208A20 | `ProcessDragonHillBraziers` |
| 0x20C820 | `ProcessDragonHillHangingPieces` |
| 0x20AFD0 | `ProcessDragonHillLowerArrival` |
| 0x2072D0 | `StartDragonHillArrivalDebris` |
| 0x2074A0 | `ResetDragonHillArrivalDebris` |
| 0x20A960 | `PlayDragonHillLowerJumpSE` |

`StageTransition_SelectByFighterZone` 0x203170 kept its name and got a plate. Saved with `/save_all_programs`. No globals were typed and no shared plates were touched.

## Offscreen buffers and bloom (2026-12-23)

The rule for every stage is STAGE_IMPORT_GUIDE.md section 29. On this stage:

* **Offscreen buffers** (Xbox size x Reflection resolution):
  * None besides the bloom's.
* **Bloom**: the lower stage only: DOA2U's {div 4, threshold 0.1315, TFACTOR 1.0}, slot 5 (0x2059F0, Init 0x20CF66). Ported.
