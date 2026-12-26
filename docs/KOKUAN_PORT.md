# Koku An (DOA2 Ultimate) as a DOA3 stage: research notes and status

Follows [STAGE_IMPORT_GUIDE.md](STAGE_IMPORT_GUIDE.md). Every address here is written to
the Ghidra projects as well.

## Status

| Step | State | Where |
|---|---|---|
| 0 Generalise the Yozakura code (guide §4) | done: the shared core is d2s.c (stage table `k_g`: row, sound bank, splat record, area rooms, boot / draw / surface / fog / props) | recomp/d2s.c, doa2u_stage.c |
| 1 Files, T: names, id 0x57, file row | done | d2s.c, doa2u_stage.c |
| 2 Both areas' grounds, walls, floor (converter) | done: area 0 221 x 192, 142 walls; area 1 156 x 180, 99 walls | doa2u_stage.c |
| 3 Stage Select row 0x10, art, flyby (script 3705); reverb rooms; lights, fog | done, by area: fog, reverb (47 / 48, slow motion 121 / 122, at DOA2U's own values: guide 13.4), the fighters' lights | d2s.c, kokuan.c |
| 4 Sound: bank (env_NK.wva + 17 footsteps), SE records 148-149, footsteps by surface | done (no ambience loop: Koku An has none) | d2s.c, kokuan.c |
| 5 Stage code: the effect inventory below | done (what is left out is listed in each row) | kokuan.c |
| 6 Props: the snowman (breaks) and two lantern posts | done; a hit into the snowman takes Lost World's prop reaction (the user's choice: `nk_props.hit_react` bit 0, d2s_prop_reaction in 0xA7990) | kokuan.c, d2s.c (D2SProps) |
| 7 The fall from the walkway to the courtyard (transitions 1-3) | done: DOA3's over-the-wall fall on the walkway's 0x18 walls for hits and wall throws (0xABAE0 / 0xABB40 approve 0x57 there; StartWallSplatReactions runs Lorelei's branch with Koku An's moves, row 2), the open spaces between doors let a knocked or thrown fighter through (DOA2U 0x16 = DOA3 0xE), the panels break and a broken panel is open space too (0xE, as DOA2U's 0x16); DOA2U's other fall rules are ported (the near-wall band, when a wall hit becomes the fall, no stage-fall throws on the walkway, the courtyard's thrown fighters: "Interaction rules" below); the transition is DOA3's own (DetectStageFall 0xA77B0 = DOA2U 0x107FD0): only a fighter all of whose skeleton probes are over the danger floor (Player +0x51 = 0xF) falls to the courtyard, and one that lands on the walkway after a wall hit or break stays there; at DOA3's tier switch (0xA8510, overridden: nk_tier_switch) the host switches to the courtyard's ground (d2s_set_area), and the other fighter jumps down as DOA2U's (start at Koku An's jump anchors, InitStageTransitionJump aimed at the faller's landing, DOA3's prediction 0xA1F00, with Koku An's wall rule); later rounds stay there (DOA3's tier); the fall's camera is DOA2U's scripted shots (state 0x1B, below) from the tier switch until the other fighter's jump takes it over the edge | kokuan.c, recomp_manual.c, d2s.c, doa2u_stage.c |
| 8 Danger zones: QueryStageBoundaryAndDangerWalls cases (fall edges, move boundaries) | fall edges done, with the air velocity's reflection (kokuan.c fall_edges); move boundaries (the walkway's roof beams, the courtyard's eaves) done through DOA3's own rule 0xAA8C0 with DOA3's airborne-throw lists (d2s_move_bounds, rollback.484; 2026-12-08) | kokuan.c, d2s.c, gen 0xAA8C0 |
| 8b Body falls on snow | done: DOA2U's second body-fall sound (surface 8: game SE 84) after DOA3's (0x99A40 override, d2s_body_fall) | d2s.c, doa2u_stage.c |
| 9 Online | off | |

Testing: `DOA3_YOZTEST_STAGE=57` puts the autopilot's fights on Koku An;
`DOA3_YOZTEST_AREA=1` starts them in the courtyard; `DOA3_NK_BREAK=n` has P1 hit the
snowman on the n-th live frame; `DOA3_NK_FALL=n` puts P2 against panel 0 on the n-th live
walkway frame and runs the host's side of the fall (the panel and its partner break, the
rumble, and 45 frames on nk_tier_switch alone, without DOA3's transition: the courtyard's
ground, no jump). `DOA3_NK_HIT=n` is the whole fall in a real fight:
from the n-th live walkway frame the victim (`DOA3_NK_HIT_V`, 0 = P1, idle while the CPU
attacks) is put with its back 0.57 from the courtyard wall at x = `DOA3_NK_HIT_X` (default
panel 0's -4.92; -6.56 is the open space between doors at x -7.61..-5.52) and the other
fighter 1.0 in front, again every 150 frames until a fall starts; `DOA3_NK_PAD` (hex:
analog bits 1 B, 4 X, 8 Y, + 0x100 * digital, + 0x10000 every frame) is pressed by P1
4 frames in 8 until P1 throws (02 kicks, 0C throws); `DOA3_NK_IDLE=1` sets P2's
Player.IsHuman (it copies P1's pad, so it is not idle). A short `DOA3_NK_HIT` (300) keeps
the CPU from making a fall of its own first. The probe also logs four wall queries
(0xDD4F0) from the victim's spot, each fighter's grab info on its first thrown frame
(0xAE110: +0xD is the wall check, see below), camera 0's state, eye, target and field of
view, and the fall camera's shot, the faller's landing (0x5CE8CC) and the shot's end. Each frame is logged (`probe`: both fighters' position, state, move, AnimDef `an` (+0x2C), the fall-move flag `ft` (0x9B2730), fall
and wall bytes), screenshots follow the fall, and the game exits 240 frames after it.

## The DOA2U stage

| | |
|---|---|
| STAGE_ID | `STAGE_ID_KOKU_AN` 0x13 |
| Files | `StageFileIDs` 716 / 717 = datahdd.afs **178 / 179**: `stage_NK.xpr` 5,341,184 bytes, `sNK_dat.bin` 160,000 |
| Ambience | `env_NK.wva` (datahdd.afs 398, 53,572 bytes) |
| Callbacks | `StageDrawFuncTables[0x13]` -> 0x74EFB0: `KokuAn_Init` 0x1EFA50, `KokuAn_UpdateAndDraw` 0x1F01B0, `KokuAn_Lifecycle` 0x1EE740 |
| Code | 0x1E75A0-0x1F0500: 82 functions (Init 24 / 6 KB, UpdateAndDraw 78 / 33.7 KB) |
| Props | `KokuAn_GetPropCollider` 0x1ED8C0 (3 props: 0 from 0x752614, 1-2 from 0x750E48 + id * 0x1C, y from the ground), `KokuAn_IsPropDisabled` 0x1ED950 (prop 0 by 0xE374C0), `KokuAn_OnPropImpact` 0x1EA540 (prop 0: 0xE37D04 = param, its animation restarts) |
| Footsteps | `StageSurfaceSE_KokuAn` 0x1EE500: area 0 surface 1; area 1 floor 6 -> 8, else 0 |
| Stage Select | DOA2U select row 6 (name sprite 0x50036, preview 0x50010) |
| Reverb | rooms 47 / 121 (0x6E3128 + 0x13 * 8) |
| Flyby | 0x63FC90 + 0x13 * 8 -> list 0x63FC40, 1 script |
| Stage SE row | 0x7AD248 + 0x13 * 12 = {7, 11, 11} |

### Two areas (`SubStageID`)

`SetupFloorAndWalls` 0x143B10 -> area 0 `0x13F870`, area 1 `0x13F950`. Unlike Yozakura,
each area is a **top-level dat section** (sections 0 and 1, each `{grid, wall vertices,
wall definitions, end}`). The dat has 4 sections (0x20, 0x1566C, 0x239A0, 0x26FCC); 2 and
3 are still to be identified.

| | Area 0 (upper) | Area 1 (lower) |
|---|---|---|
| Cell, ref y | 0.25, 0.015 | 0.25, -1.001 |
| x, z | -31.5..23.5, -30.25..17.5 (221 x 192) | -23..15.75, -35..9.75 (156 x 180) |
| Floor values | 0 (6,670), 15 (35,762) | 5 (641), 6 (3,245), 15 (24,194) |
| Walls (137 / 99) | 0x10 x6, 0x12 x65, 0x14 x15, 0x16 x6, 0x17 x10, 0x1A x18, 0xFE x17 | 0x17 x14, 0x1A x57, 0xFE x28 |

* Area 0's 0x14 walls are DOA2U's fall-over walls (`IsFallOverWallType`). Over them, a
  fighter's WallSplatState goes to 4, and `FUN_00101B80(0x13, SubStageID 0)` allows the
  fall, so `FallingState` becomes FALLING. `StartWallSplatReactions` 0x107550 has a Koku
  An case for SubStageID 0.
* `GetNextTransitionID` 0x1441B0 (Koku An): transition 1 if x < -3.5 and z <= -x - 14;
  3 if x >= -3.5 and z <= x - 7; else 2. In `TransitionDefinitions` 0x6A7E98, Koku An's
  entry has type 2 and no extra info.
* Floor values 5 and 6 in area 1 pick the footsteps (6 -> surface 8). DOA2U also makes
  both slippery: a hit fighter slips on 5, 6 and 9 (0x104AE0, through 0x14B400). DOA3
  slips only on its material 6 (0xA9AD0), so both map to DOA3 6. The footsteps still read
  DOA2U's 5 / 6 (`s_floor2u`). Until 2026-12-08, 5 went to DOA3 5 and that part of the
  courtyard did not slip (the user's report). A scripted courtyard fight now counts both
  fighters on a slippery floor in every frame.
* `QueryStageBoundaryAndDangerWalls` 0x105380 has two Koku An cases:
  * falling in area 0: the 2 segments at 0x440E28 ((3.8, -5.6)-(0.8, -2.6) and
    (-8.4, -2.6)-(-11.4, -5.6)), QueryFallEdgeShapes 0x101620 -> TestFallEdgeSegment
    0x101500, wall type 0x19 and the air velocity reflected at half speed: they keep the
    faller out of the courtyard's corners by the walkway. Ported as a push back out of
    them while the faller is FALLING (0x9B26BC = 1; kokuan.c fall_edges). The velocity
    reflection is ported too: DOA3's air velocity is 0x5CE7D8 / 0x5CE764, and while
    IsFighterOnAirTrajectory 0xA28C0 (DOA2U 0xF3080) holds, the part moving into the
    edge is reflected at half speed (v -= 1.5 n);
  * move-dependent boundaries: 0x440878 (24 polyline sets, the blocks between the
    walkway's corridors) / 0x440960 (1, the courtyard), wall type 0x11, only while
    GetBoundaryMoveRequirementMatch 0x10B960 matches (the opponent in one of the throws
    listed at 0x6AC84C / 0x6AC844 / 0x6AC7E8 as {u8 character, u8 kind, u16 move}, about
    25 moves of characters 4, 5, 6, 9, 0xD, 0x11). They are the walkway's roof beams and
    the courtyard's eaves: a throw or hold that carries the fighter up stops there.
    **Ported through DOA3's own rule** (2026-12-08, the user's report: "the higher parts
    of the interior don't have any walls"). DOA3's 0xAA8C0 does the same thing for its
    own stages (Ice Cave, Tao, Azuchi's room): its airborne-throw lists 0x2D2F40 /
    0x2D2F90 for the opponent, then 0xAA6A0 on sets of the same format. A hit is type 9,
    with both fighters held. `move_bounds_load` (d2s.c) copies the 24 + 1 sets from the
    player's DOA2.xbe at boot. The rollback.484 hand edit at 0xAA8C0's stage switch hands
    them to DOA3's Tao case for Koku An's area.
    * DOA2U's move lists name DOA2U's move ids, so DOA3's lists stand in for them (the
      moves are DOA3's).
    * Sweep (0xAA6A0 over a 0.5 grid): area 0 is bands across the walkway with free lanes
      between them; area 1 is a band about 2 wide inside the courtyard's rim (x -10..-8,
      0.5..2.5, z -6..-4), the middle free.
    * A forced test, with the lists skipped, pushed fighters standing in a band out to its
      edge (z 0 -> 0.45). The autopilot's characters never matched the lists in 400 s, so
      this needs a hand test with a listed throw.

### Interaction rules (the DOA2U survey, guide 11.1)

These are DOA2U's shared fighter and wall rules that test Koku An's id. Each is ported
(the move boundaries above through DOA3's own rule).

| Rule | DOA2U | DOA3 | Port |
|---|---|---|---|
| Near-wall band: a fighter over the danger floor but just inside the courtyard's walls does not start the stage fall yet; its facing and wall type are set so that landing there gives DOA2U's ledge fall (0x1041B0, DOA3 0xA9420) instead of a cancelled fall | CheckKokuAnFallNearWall 0x1019F0 (called from DetectStageFall 0x107FD0) | none; DetectStageFall 0xA77B0 | edit at loc_000A7820: `nk_fall_band` (area 0; z < -3.6 and x > 2.8: facing 0x8000; z < -3.6 and x < -10.4: facing 0; -10.4 < x < 2.8 and z > -3.6: facing 0x4000; wall type 0xE). Reached only past the fall-state gate 0xA8240, as in DOA2U, so it needs a hand test |
| When a wall hit becomes the fall | ProcessWallSplatAndSlamEffects 0x107B60 | 0xA8B10 | edit at loc_000A8C9C: `nk_fall_kept`. On the walkway the fall is kept when the fighter was hit or thrown toward the wall (0x9B25BC 2 / 4), its impact is pending (0x9B2568), it is within 3.0 or a side hit, it is not the winner in its win pose, and the other fighter is neither splatted nor falling. Otherwise it is a splat |
| The fall's landing after a door | StartWallSplatReactions 0x107550: row 2 leaves 0xDF3C60 clear, so BeginAirborneStageFall 0x107F20 gives the fall reaction (heavy landing) over the danger floor | Lorelei's branch of 0xA7990 sets 0x9B2730 on every row, so 0xA92C0 kept the door knock (0x41AD, landing in the ordinary 0x4215) | recomp_manual.c `a7990_row` clears the flags on row 2 (the user, 2026-12-20: the heavy fall worked in the open spaces, not through the doors). Measured: a throw through panel 0 now goes 0x41AD -> 0x4241 -> 0x4245 (AnimDef 0x226E), as the open space's 0x423E -> 0x4242 |
| No stage-fall throws on the walkway | CheckStageFallThrowRequirement 0x104310 | 0xA96A0 | edit at loc_000A96F8: `nk_stage_fall_throw_off` (area 0) |
| The courtyard's thrown fighters (secondary group) | CheckSecondaryFallOverStage 0x101C00 (Koku An in SubStageID 1) | the group 0x37 / 0x40 / 0x43 / 0x4C in 0xA7990, 0xA8B10, 0xABA50 | `d2s_secondary` (d2s.c; 0x13 answers in area 1) |
| Fall-edge bounce | QueryStageBoundaryAndDangerWalls 0x105380 | 0xA28C0 for the air test | fall_edges (above) |
| Broken doors | a broken panel becomes 0x16 | 0xE | panel_wall writes 0xE (was 8, which kept the door solid) |
| Snowman reaction | SelectKokuAnPropSplatType 0x1EA860 | Lost World's case in 0xA7990, HandleLostWorldPropImpact 0x11AAE0 | the user's choice: Lost World's reaction (`hit_react`) |
| Body fall on snow | PlayBodyFallSE 0xE5AD0, row entry 5 | PlayBodyFallSoundEffect 0x99A40 (rows of 5) | `d2s_body_fall`: SE 84 after DOA3's |

Seen in a scripted fight (`DOA3_NK_HIT=300`): "over-the-wall: fighter 1 kept (distance
1.57, side 0)", panel 0 broken, the fall to the courtyard; "body fall: P2 surface 8 ->
second SE 0x4013". The bank is now 18 game_se waves (123,880 bytes). The near-wall band
and the snowman's reaction still need a hand test.

DOA3 has multi-area stages of its own: `StageMode` 0x591F50, with per-area setters in
`SetupFloorAndWalls` 0xDBA40 (Lorelei 0-4, Ice Cave 0-1, DOATEC HK inside 0-1, Lost
World, Azuchi outside, ...). Its fall machinery hosts Koku An's fall.

### The fall, DOA2U against DOA3

DOA3's transition code is DOA2U's, renumbered, so the port mostly lets DOA3's run:

| | DOA2U | DOA3 | Port |
|---|---|---|---|
| Wall hit -> splat state | ClassifyWallSplatOnWallHit 0x103E30, splat trigger 0x1025D0 | 0xA8EC0, 0xA6D90 | 0x14 -> DOA3 0x18; 0x16 (open spaces between doors) -> 0xE, the pass-through (state 3) |
| Fall allowed on the stage | IsStageFallOverWallAllowed 0x101B80 (0x13 in SubStageID 0) | 0xABAE0 / 0xABB80 (hits), 0xABB40 (wall throws, from 0xAAF10) | 0xABAE0 and 0xABB40 approve 0x57 in area 0 |
| Thrown toward a wall | CheckThrownTowardWall 0x104B50, wall-throw setup 0x1091B0 (table 0x440F60, IsWallTallEnough 0x106360) | 0xA9BD0, 0xAD790 (table 0x21E3F8, 0xAB380) | as DOA3's; the over-the-rail throw flag (DOA2U 0xDF3C3C, DOA3 0x9B270C) is not Koku An's in either game |
| Splat reactions | StartWallSplatReactions 0x107550 (Koku An: row 2 of the splat moves) | 0xA7990 (Lorelei: row 1, the flip over the rail) | run as Lorelei's with row 2 in row 1's place; a fighter thrown toward a wall at its side (DOA2U's Koku An case: row 5, 0x2D3C70, no fall) runs as stage 0x13, whose case DOA3 kept |
| Danger floor -> stage fall | CollideWithStages 0xEA080: nine skeleton probes (bones 0x69947C, bits 0x699518: 2,1,9,3,13,7,14,8,0 / 8,4,2,1,8,8,4,4,8) OR a bit into Fighter +0x55 where the floor under the probe is past the ring (> 14) and a wall is near (GetCellTypeAt 0x146A60); DetectStageFall 0x107FD0, for a fighter passing through (state 3) or FALLING: +0x55 = 0xF -> InStageFall (+0x54), the stage fall move, the faller reported; landed first -> cancelled unless the wall is a fall wall | ProcessFighterWallContacts 0x93210 (tables 0x2DADC0 / 0x2DAE60, floor >= 8, GetFloorMaterialOrBoundary 0xDC5E0) -> Player +0x51; DetectStageFall 0xA77B0 -> +0x50, 0xA92C0, faller 0x59301C, 0x9B243E | DOA3's own: the converter's walkway floor 15 -> 8 is the danger floor; the wall hit or break alone does nothing (a kick through panel 0: +0x51 04 -> 0C -> 0E -> 0F as the fighter flies over the courtyard, the fall 19 frames later; jabs and pushes against the wall: +0x51 01-08, no fall) |
| The switch | ProcessStageTransition 0x108200 (case 0/1: the faller's physics y down to the ground + the drop offset, TransitionDefinitions 0x6A7E98 row 0x13: type 2, offset 0), TransitionState 0x87D570 / SubStageID, GetNextTransitionID 0x1441B0 | 0xA72A0 (0xA8420 the offset, 0 for 0x57), ApplyStageTierSwitch 0xA8510, 0x9B243E, tier 0xC59863 / 0xC59862 | DOA3's; 0xA8510 is overridden on Koku An's walkway (nk_tier_switch): the courtyard's ground (d2s_set_area), the TransitionID from the faller's side, 0x9B273A / 0x9B25AC cleared as 0xA8510 clears them; TransitionID kept |
| The fall's camera | SelectCameraStateForBattlePhase 0x3C8D0 asks for state 0x1B (ProcessScriptedStageCamera 0x32A90) when StageTransitionPhase changes, at the tier switch; one of the first group of matching shots of 0x64A560 ({script, keyframes, stage, TransitionID, fighter}) at random: Koku An's 0x649AE0-0x649CC0, two per TransitionID, one keyframe (0x5C bytes) each; UpdatePositionAndRotation 0x34510 | state 6 (0x21DD0: 0x21ED0 / 0x22A60 / 0x22520, DOA3's own shots), asked by 0x244C0 at the tier change through RequestCameraState 0x29BF0; after any state 0x268D0 (smoothing, IsLocked +0xAC4), 0x27100 (update mode 1: eye kept 3.5 from the target) and 0x26DD0 -> UpdatePositionAndRotation 0x28170 (EAX the update mode +0xABD, ESI the camera; angles +0x20 / +0x24, distance +0x2C) | DOA3's request at the tier switch; on Koku An 0x21DD0 runs nk_fall_camera: DOA2U's shots read from DOA2.xbe, their update mode and angles written to +0xABD / +0x20 / +0x24 / +0x2C so 0x28170 builds DOA2U's pose; end condition 5 (the other fighter's InStageFall, DOA3 +0x50 alone: set when its jump takes it over the edge; FallingState 0x9B26BC is set on both at the switch, so it is no test) hands back through 0x232F0 |
| The other fighter's jump | 0x1027B0 (start; Koku An's anchors 0x1E92C0: tables 0x750528 / 0x7505A8 / 0x750618 by TransitionID, nearest to the fall's start 0xDF3BF8), InitStageTransitionJump 0xF39E0 (target AirTargetPositions 0x8A98DC; Koku An wall rule) | 0xA6F80 (start; 0x9B26C4 / 0x9B2832), 0xA2AF0 (target 0x5CE8CC; the wall rule still tests stage 0x13) | nk_jump_anchor fills 0x9B26C4; the target is DOA3's own prediction of the faller's landing (phase 2: StartStageFallFlight 0xA1D70, PredictStageFallLanding 0xA1F00 -> 0x5CE8CC); 0xA2AF0 runs with the bank at 0x13 |

### Engine pieces Koku An uses that Yozakura did not

* the stage particle pool: `StageParticles_ResetPool`, `_AssignPool`, `_Update`, `_Draw`,
  `_EmitFighterBreath` (0x7525A0);
* tiled render targets: `SetupStageTiledTarget`, `ClearStageTiles`;
* a post-FX slot: 0x273C40 / 0x273CB0 / 0x272030;
* `ApplyFighterLighting`;
* its own fog: 0x751CD0 or 0x751CF0 by its state at 0xE37330;
* stage-state sync (`Net_*`): offline, not needed;
* replay hooks: 0x26F290 / 0x26F350;
* `SetExtraEffectFunc` slots 0 (0x1EF6D0), 3 (0x1EE7B0, the particles) and 5 (stubbed in
  fights).

### Effect inventory

UpdateAndDraw (0x1F01B0) per frame: ProcessKokuAnAreaState
0x1EE850 (the area state, the frame's lights saved), SelectKokuAnCameraRegion 0x1E77C0,
SyncKokuAnPanelStates 0x1EB0D0, RecordKokuAnFighterPositions 0x1EE450, 0x1EA710 (lights),
the area's fog, then one of two draw lists (the courtyard for states 2-3, the walkway
for 0-1), ApplyKokuAnAreaReverb 0x1EACB0, 0x1EA710 again, and extra effects 0
(DrawKokuAnUpperReflection 0x1EF6D0) and 3 (DrawKokuAnParticles 0x1EE7B0). The slot's
+0x87 flag (a reset) runs 0x1E90D0 and ResetKokuAnPropPieces first and stops SEs 0xCC /
0xCD (emitters 204 / 205).

| Effect | DOA2U | State |
|---|---|---|
| Area state, draw lists in DOA2U's order (scenery tables, instances, remap / camera region) | 0x1EE850, 0x1E75F0, 0x1E77C0, draw functions 0x1E7850-0x1EC170 | done |
| Occlusion fades (39) | ProcessKokuAnOcclusionFades 0x1EAD20 (0x74F068) | done (transition masks with the fall) |
| Light sets 2-4 for the scenery | ApplyKokuAnLightSet 0x1EA560 | done |
| Fog by area | 0x751CD0 / 0x751CF0 | done |
| Reverb by area | ApplyKokuAnAreaReverb 0x1EACB0, 0x74F060 = {47, 48} | done (d2s_area_room, DOA3's SetCurrentReverbRoom 0xA5D90) |
| Footsteps | StageSurfaceSE_KokuAn 0x1EE500 | done |
| Stage SEs | records 148 (panel break, emitter 204 0x4000) and 149 (snowman, 205 0x4001): both halt, play when triggered | done (both) |
| Props: snowman, 2 posts | interface 0x750E34 | done |
| Snowman break: 66 pieces, 45 chunks, 5 puffs, SE 149 | BreakKokuAnSnowman 0x1EFCC0, ProcessKokuAnPropPieces 0x1F00F0, callbacks 0x1EDC80 / 0x1EDD80 / 0x1EDE70 / 0x1EF5D0 / 0x1EDF80, DrawKokuAnProp 0x1EE050 | done (mended at each reset, as Init) |
| Snowman camera fade | ProcessCylinderOccluderFades 0x14B690 on 0xE37DAC | ported 2026-12-20 (kokuan.c draw_prop): never under 0.2, opaque at 1, else faded |
| Paper panels breaking (walkway): debris, rumble, SE 148 | ProcessKokuAnPanelBreaks 0x1EF1A0, BreakKokuAnPanel 0x1EECD0 (14 pieces each for the panel and its partner, 0x750380 / 0x750508), MoveKokuAnPanelDebris 0x1EB560, DrawKokuAnPanelDebris 0x1EB7B0, SetKokuAnPanelWallType 0x1EE580 (the panel's wall to 0x16), DrawKokuAnPanels 0x1E8CB0; rumble pattern 0x2B6 | done: kokuan.c panels_frame, panel_break, draw_debris, panel_wall (DOA3 type 8); the rumble through the shared d2s_fx_rumble (pattern 0x2B6 read from DOA2.xbe, prio 6, ch 0; rollback.490) and DOA3's RequestFighterRumble 0xBB440, so DOA3's vibration option applies; panels whole again at each reset |
| Upper floor reflection | DrawKokuAnUpperReflection 0x1EF6D0 -> RenderKokuAnFloorReflection 0x1EE9C0 (mirror 0x279D60 / 0x27A430 / 0x27A690, floor draw 0x27A760 / 0x27AA70), CreateKokuAnFloorTarget 0x1EB030 -> SetupStageTiledTarget 0x279C00 (linear 512 x 256), floor shader StageSlot_CreateVertexShader 0x279B30 (0x7AF4D0 / 0x7AF4E0) | done: kokuan.c floor_reflect by DOA2U's method (d2s_mirror.c: the mirrored camera, fighters, scenery, then the 13 objects under 0x27A760's states), DOA2U's floor shader from the player's DOA2.xbe, our 512 x 256 target scaled by Reflection resolution, host marker 0xAF (below); every frame (DOA2U skips frames only above its draw budget) |
| Falling snow | StartKokuAnSnowfall 0x1EC380, ProcessKokuAnSnowfall 0x1ED780 (MoveKokuAnWalkwayFlakes 0x1E9C00 / MoveKokuAnCourtyardFlakes 0x1EC5F0; replays 0x1E9920 / 0x1ECAF0; SwapKokuAnSnowfallTypes 0x1ED0A0, CheckCameraJumped 0x356D0 -> MoveKokuAnSnowfallWithTarget 0x1ECFD0), DrawKokuAnSnowfall 0x1ED3A0: 405 flakes x 6 points x 4 sprite groups (textures 33, 34, 32, 32) | done: kokuan.c snow_*, drawn after the frame's last list (nk_late) through DOA3's ember point-sprite calls (d2s_points_*) |
| Walkway window light: the shafts under the barred windows and the pools on the floor | DrawKokuAnWindowLightShafts 0x1E8AD0: 0x74FEF0 {object, fade}, 16 sheets (0xD9-0xE0 fade 14, 0xCD-0xD4 fade 16; four a window, a box from the window down into the walkway), SRCALPHA / INVSRCALPHA, DrawObjectIfVisible (0x287B20) at 1 and DrawObjectEx 0x400 faded. Init (0x1EFA50 -> 0x1E8A80) sets all 16 SetXPRObjectRenderFlags (1, 1): no depth writes, id low byte 3, so both queue them to the depth-sorted list 3. DrawKokuAnLatticeAndFloorLight 0x1E7850: the pools 0x1F6 (five floor quads), DrawOpaqueObject under SRCALPHA / ONE (alpha word 1: list 1) | done: kokuan.c draw_1e8ad0 draws the shafts through 0x17DD20 (d2s_draw_alpha); render_flags_init (Init's flags, all 24 of them) gives them word 2 and no depth writes, DOA3's sorted list. Until 2026-12-20 they went through the stage draw at 1 (0x17D900), ahead of the fighters, and only a sliver of each shaft showed (the user: "bald / wrong alpha"); then into the last list with the file's depth writes, where the sheets covered each other (the user: "the light shafts override each other"). The pools: draw_1e7850, depth writes off by the core's rule for added glows ahead of the fighters' blended parts (d2s.c added_before_hair; STAGE_IMPORT_GUIDE rule 9) |
| Lanterns, their glows and halos | ResetKokuAnLanternCylinders 0x1EA2F0, DrawKokuAnLanterns 0x1EA3A0 (ProcessCylinderOccluderFades 0x14B690 on 0xE37D08), DrawKokuAnLanternGlows 0x1ED970: glows (object 0x93, 6, 0x750EB8, the lower of two fades), halos (object 0x94) at the 4 lanterns 0.6 toward the eye at their cylinders' alpha, 8 more on the walkway (0x750FD0) at 1 | done: kokuan.c cyl_fades, draw_1ea3a0, draw_lantern_glows (cutscene 0x12's second set not ported, as 0x1EA710) |
| Breath | StageParticles_EmitFighterBreath 0x1A81E0 (emitter 0x7525A0), StageParticles_Spawn 0x1A7FC0, _Update 0x1A7C10 -> ProcessBreathPuffParticle 0x1A7C80, _Draw 0x1A7E40 -> DrawBreathPuffParticle 0x1A7EF0 (object 0: Koku An's resource table 0xE37DA8 is never written) | done: kokuan.c breath_* (the panting face state +0x3D bursts left out: DOA3 has none) |
| Deformable snow (courtyard): feet and bodies press prints, the snow piles a little around them | the shared deformable ground ProcessDeformGroundFrame 0x273CB0 (0x271E20-0x273CB0), config g_dwKokuAnDeformConfig 0x752560 (objects 185, 420), CreateDeformGround 0x272FB0 in the load hook 0x1EAB80, StartDeformGroundRound 0x273C40 in Init | done: d2s_deform.c (shared, for White Storm / Miyama winter / Island later); DOA3's shadows put onto the snow (below) |
| Snow spray: fighters' landings, falls, slides and hits kick up clumps (types 0-2, drawn as objects), streaks (3, 4) and puffs (5+), lit by distance to two points | shared system 0x26F290-0x271E00: Koku An's setup 0x1EAA20 (0x2717A0, config 0x752590, mode 0), emit logic 0x270040 -> 0x26F920, motion 0x26FD40, matrices 0x26F350 (callbacks 0x26F520 / 0x26F5C0 / 0x26F680), draw 0x2718E0 (object 0x188, textures 0x1D / 0x23 / 0x24, vertex shader 0x7AE224) in DrawKokuAnParticles | done: kokuan.c spray_* (EmitFighterSnowSpray 0x270040 on DOA3's bones and Player bytes: +0x2E move with DOA2U's common move numbers, +0x33 state, +0x4B MountState, +0x40 splat; SpawnSnowSprayGroup, MoveSnowSprayParticles; clumps 509-511 as stage objects; streaks and puffs as point sprites lit by DOA2U's two-point distance terms, size from a unit quad because DOA3's copy of object 0x188 is empty). Left out: the close-up-camera ring (type block 7) and four DOA2U characters' special-move dust (DOA2U move lists) |
| Fighter lights by area | ApplyKokuAnLightSet sets 0-2: walkway 0x751490 (win pose / menu 0x7515F0), courtyard 0x751750 / 0x7518B0 | done (the core's fighter-light proxy takes the stage's own, GuestStage.fighter_lights) |
| Replay / net sync | SyncKokuAnPanelStates 0x1EB0D0, SyncKokuAnPropState 0x1EF8D0, ProcessKokuAnAreaState 0x1EE850 (+0x44 area), the +0x87 reset at the replay's start | done 2026-12-22: kokuan.c `nk_replay` / `replay_apply` (panels' bits, pending break, snowman hit / broken, random state; the snowman's break rebuilt from its recorded random state, steps and push), the area from DOA3's tier byte, the core's reset at the replay's start; break detection and the fall edges off in replays. DOA3's replays play recorded frames (they do not re-run the fight). Net sync: not needed offline. Flake replays (0x1E9920 / 0x1ECAF0): ambient, not ported |

### Findings

* **Deformable snow.** A grid of points on cell corners (0.125) over the courtyard's
  snow (105 x 156; 9290 vertices of objects 185 and 420 on 9211 points), each
  {displacement, speed, flags}. Bones low over the ground press the 4 points around
  them (bilinear weights) down by 0.024 / level of speed and lift their 8 neighbours by
  0.0048; the speed decays each frame; the displacement is held in [-0.1, +0.0375], and
  a point that reaches the bottom stays there until the round's reset. The level is 2
  with a low camera (eye and target under 1.5), 1 otherwise. Peaks standing 0.075 over
  their neighbours are pushed down. Normals are recomputed around each fighter's bone 4
  only. DOA2U's first 15 bone ids are DOA3's. DOA3's geometry cache compares the vertex
  bytes, so writing the guest vertex buffer shows. The host restores the vertices as
  loaded at each reset (DOA2U takes the displacements off and recomputes every normal).
* **Shadows on the snow.** The snow stands 0.14-0.2 over the dat's ground (fighters'
  feet sink into it). DOA2U's shadows are the models' stencil volumes and fall on it;
  DOA3's are per-bone volumes hung from a plane 0.2 over the ground
  (DrawFighterShadowVolumes 0x513A0, CalculateShadowPlanePoint 0x51790), which cut
  through the snow so only the prints showed shadow, in hard black wedges. Over the
  deformable ground the plane is now the snow surface as loaded under the fighter
  (recomp_manual.c sub_00051790, d2s_deform_surface).

* **Floor reflection.** DOA2U mirrors the camera: a LookAt from the eye mirrored about
  the fighters' mean ground height (0x279D60). It renders into a 512 x 256 target and then
  draws the 13 floor effect objects with a shader of its own (0x7AF4D0 / 0x7AF4E0).
  * The shader: oPos = v0 * c0-c3; oT0 = v0 * c4-c7, scaled by c16.x / c17.x (the
    linear target's width and height); c4-c7 are the projection through the mirrored
    camera (0xE60C70).
  * Stage 0: colour is the target's, alpha its alpha * TFACTOR 0.275. The target is
    cleared to 0, so only what the mirrored scene drew reflects.
  * The port runs that sequence through the shared mirror module `d2s_mirror.c`
    (guide 0.1 / 11.3). kokuan.c `floor_reflect` does it in one pass:
    1. `d2s_mirror_begin`: 0x279D60 + 0x27A430 (the mirrored view, our 512 x 256
       target, the clear, the polygon offset).
    2. The fighters (`d2s_mirror_fighters`).
    3. The stage's lights and the scenery, through a render list of its own.
    4. `d2s_mirror_end` (0x27A690).
    5. The 13 objects under DOA2U's states (`d2s_mirror_floor_begin` /
       `d2s_mirror_object` / `d2s_mirror_floor_end`: 0x27A760 / DrawEffectObject /
       0x27AA70).
  * Our target is swizzled, so c16 / c17 are 1. It is registered with the host, so the
    Reflection resolution setting scales it (4096 x 2048 at 8x).
  * Until 2026-12-08 the port ran DOA3's water pass 0xE31E0, one pass per floor object,
    the other 12 into an empty 64 x 64 target. That pass mirrors the world under the real
    view, and on this host the reflected scene and fighters came out black (the user's
    report, "the reflected characters have black textures"). Drawn with the plain view
    they had their colours. The mirrored camera fixes it.
  * The host's vertex path divides T0 by q per vertex (the NV2A divides per pixel), and
    D3D11 then interpolated the result perspective-correctly. That bent the mirrored
    picture into chevrons over these coarse objects. Marker 0xAF (NOP 0x100, top byte)
    has the host draw them with rhw 1, screen-linear (nv2a_pgraph_state.h). This is exact
    at the mirror plane, where the mirrored camera's projection is the screen's upside
    down.
  * DOA3's ice cave and Azuchi floors are finely tessellated; they do not send the marker
    and are unchanged.
  * The marker also sends these draws through the guest's own register combiners
    (`program_combiners`, nv2a_pgraph_d3d11.c). Without it, the host's texture-stage
    approximation took a sampled render target's alpha as is and never applied TFACTOR:
    alpha came out 1 where the mirror image had anything, not 0.275. The reflection was
    nearly opaque (the user's report, "koku an's reflection is way too strong",
    2026-12-08). A run with TFACTOR 0 still showed it at full strength, and skipping the
    13 objects removed it, which located the fault.
* **Area state.** 0xE37330 is (SubStageID != 0) + 1 each live frame, 3 at Init, and is
  saved in the replay (+0x44 low nibble) and the net stage state. A change resets the
  particle pool and recreates the reflection target (CreateKokuAnFloorTarget 0x1EB030).
* **Reverb.** The stage row's room (47) is the walkway's; the courtyard uses 48. DOA2U
  applies it every frame (area 0 during camera state 0x1B, the fall's transition camera).
  DOA3 has the same idea for its multi-area stages (ApplyStageModeReverbRoom 0x1046A0),
  through SetCurrentReverbRoom 0xA5D90, so slow motion's end restores the area's room.
  The core gives each stage six presets: room, slow motion, area 0, area 1, and each
  area's slow-motion room. DOA2U's GetStageSlowMotionReverbRoom 0x14A140 gives Koku An
  121 on the walkway and 122 in the courtyard; `d2s_area_room` writes the area's room into
  the stage's row, which DOA3's 0xE89A0 reads.
* **The reverb was far too echoey (fixed 2026-12-08).** Room 47 (1.3 s, lReverb -124 mB)
  went through the host's corrections for DOA3's effects image (decay ×4.3, +620 mB):
  a 5.6 s tail, 8 dB over DOA3's wettest stage room. DOA2U's rooms are written for its
  own image (`xtalkamp.bin`), so `d2s.c` `doa2u_room` now undoes those corrections when it
  copies them. The walkway plays at 1.3 s / -124 mB, the courtyard (48) at 0.7 s /
  -500 mB (guide 13.4).
* **No ambience.** Koku An's two SE records halt at once; they only play when triggered
  (148 by a panel break, 149 by the snowman). Stage SEs 0xCC / 0xCD stopped at a reset
  are emitters 204 / 205.
* **Props.** StageProps_Count3 0x22CD60: three props in both areas. The snowman (0) at
  0x752614 (-4.8, -10.5), radius 0.5, height 1.5, and lantern posts 1-2 (0x750E48,
  radius 0.15, height 2.43). KokuAn_OnPropImpact records the hitter in 0xE37D04; the
  courtyard's next frame breaks it. Broken, IsDisabled takes it out of the collision.
* **The snowman's fade** (DrawKokuAnProp 0x1EE050). Its fade cylinder 0xE37DAC is filled
  by the static initialiser at 0x343510 (re-read from the disassembly 2026-12-20; the
  decompile had made the top z, -10.5, and the port drew it opaque): x / y min / z the
  place 0x752614, y max 1.5 (0x3C1B50), radius 0.5 (0x3C1A40). ResetKokuAnPropPieces sets
  its alpha to 1 (0x14A9C0). While whole, ProcessCylinderOccluderFades (cylinders, 1, 0)
  runs on it each frame, the alpha is held at 0.2 or more (0x3C2C14), and object 0x8E
  and pieces 59-65 are drawn opaque at 1, else with DrawObjectEx 0x400 at the alpha.
  Tested with `DOA3_YOZTEST_CAM` inside the cylinder: the log's `snowman fade 0.20`.
* **Frame rate byte.** Ghidra's `Core::Ui::Menu::CursorSpeed` (0x87D48E) is the frame
  rate (60, or 60 / the slow factor), now g_bFramesPerSecond. Piece lives are 5 s, puffs 7 s.
* **Stage space** is DOA2U's world translated by (0, 1, 0) (0xE372F0); DOA3's world matrix
  is the identity, so DOA2U x / z are DOA3's.
* **Wall throws.** A throw goes toward a wall only if its grab info (0xAE110, EAX the
  victim; DOA2U the same table read by CheckThrownTowardWall 0x104B50) has +0xD set; +0x10
  is the reach and +0x14 the angle. Then 0xA9BD0 -> ApplyWallThrowSetup 0xAD790 ->
  0xAAF10 -> 0xABB40 (approved for 0x57 in area 0) -> 0xB32E0, whose table 0x2D2A18 {char,
  victim state, victim move} picks the reaction (DOA2U 0x10BBA0, 0x6AC3C8). Measured: Lei
  Fang's 0x015F (+0xD 1) and 0x0161 throw toward the wall; 0x0161 at panel 0 set the
  wall-throw flag 0x9B2898, broke the panel and gave the fall; her plain 0x0084 (+0xD 0)
  never goes toward a wall, in DOA2U either. So only wall throws break panels, as in
  DOA2U.
* **The fall's camera** (state 0x1B in DOA2U). Shot type 1 (0x649AE0 / 0x649BA0 / 0x649C60
  for TransitionID 1 / 2 / 3): the eye at the faller's landing (AirTargetPositions, ground
  height) + (4.91, 0.974, -1) / (0, 0.974, -4.91) / (-4.91, 0.974, -1), looking at the
  fighters' middle + (0, 0.201, 0) (hip bones), update mode 1. Type 2 (0x649B40 / 0x649C00
  / 0x649CC0): round the middle at pitch 10, yaw 20.574 / 100.673 / 190.777, distance 6.09,
  each frame +0.2 yaw and -0.02 distance, update mode 0. Both: field of view 35.5, end
  condition 5 (the other fighter in its stage fall: the jump). 0x32A90 stops at the first
  group of matching keys, so the catch-all row 0x647388 (-1, -1, -1) is never Koku An's.
  DOA2U asks for the shot when StageTransitionPhase becomes nonzero, at the tier switch,
  not at the wall hit; the landing is then DOA3's own prediction (phase 2, 0xA1F00 ->
  0x5CE8CC), and the ground under it the courtyard's. End condition 5 is InStageFall alone
  (DOA2U Fighter +0x54, DOA3 Player +0x50): the jump starts only while the jumper's flag is
  clear (0x1027B0), and DetectStageFall sets it when the jump takes the jumper over the
  edge (about 47 frames after the switch). An earlier test that also counted FallingState
  (0x9B26BC), which the switch sets on both fighters, ended the shot on its first frame.
* **The danger floor** (user's correction 2026-12-08: the transition is not the wall hit).
  Both games decide the fall the same way: each frame nine skeleton probes (DOA2U
  0x69947C / 0x699518, DOA3 0x2DADC0 / 0x2DAE60) look at the floor; a probe over a cell
  past the ring (DOA2U floor 15 on the walkway; DOA3 >= 8, which the converter writes)
  with a wall near ORs its bit into Fighter +0x55 (DOA3 Player +0x51). DetectStageFall
  (0x107FD0 / 0xA77B0) starts the stage fall only at +0x55 = 0xF, for a fighter passing
  through or FALLING; one that lands first has its fall cancelled unless the wall is a fall
  wall (DOA3 types 0xE / 9 / 8 / 0x17 / 0x16). The port used to switch at the wall hit; it now
  leaves the decision to DOA3 and overrides only the tier switch's ground (0xA8510).
  DOA3's camera +0xABD is the update mode (0x26DD0 passes it to 0x28170), not a distance
  flag: left at 0 the eye was rebuilt from stale angles.

## Offscreen buffers and bloom (2026-12-23)

The rule for every stage is STAGE_IMPORT_GUIDE.md section 29. On this stage:

* **Offscreen buffers** (Xbox size x Reflection resolution):
  * The walkway floor's mirror target, 512 x 256.
* **Bloom**: none in DOA2U.
