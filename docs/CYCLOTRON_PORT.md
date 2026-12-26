# The Cyclotron (DOA2 Ultimate) as a DOA3 stage: research notes and port spec

Follows [STAGE_IMPORT_GUIDE.md](STAGE_IMPORT_GUIDE.md), with
[KOKUAN_PORT.md](KOKUAN_PORT.md) as the model. Research only: nothing is ported yet. Every
DOA2U function and table named here is also in the Ghidra project. They carry the
`Cyclotron_` prefix and a plate with a "doa3-recomp:" plan.

The stage is one round arena: a small octagon of electrified barriers inside a large
machine hall. Its danger zone is the octagon itself. A fighter that hits a barrier hard,
or is slammed near one, sets off an electrical event with lightning or sparks, a screen
flash, the stage glow, a fog flash and a sound. DOA2U also adds extra damage. The hall
around the ring is decoration: orbiting energy balls with arcs between them, rotating
parts, elevators, and a heat shimmer at the two gates.

## Status

| Step | State | Where (planned) |
|---|---|---|
| 0 Shared core: D2S_COUNT + 1; `replay_ground` learns `mov eax, imm32` / `mov [moffs], eax`; stage SE bank larger than 0x36000; glow divisor in the 0xAE marker | not started | doa2u_stage.c, d2s.c, d3d8_post_glow.c |
| 1 Files, T: names, a DOA3 id from 0x4E-0x5D (the coordinator picks one), its own dmy.bin bank entry, file row | done (rollback.486, shared-core pass): DOA3 id 0x51, select row 0x14 (singles and Tag), dmy.bin bank 34, dip switch Cyclotron2U, skeleton cyclotron.c (cy_) with boot returning 0 (the stage stays off until it draws); STAGE_IMPORT_GUIDE.md 22 | d2s.c, doa2u_stage.c |
| 2 Ground and walls (one area; 0x14 -> DOA3 0xC, floor 15 -> 8) | done (rollback.486): k_stage row; host test 2026-12-08: 79 x 79, 32 walls; dat 15,540: **the dat has two sections**, so out_src is {-1, 1}; bank 599,548.  | doa2u_stage.c |
| 3 Stage Select: row 17 (singles and Tag), art, flyby script 0x5D; Random; automatic picks; reverb 85 / 159; lights, fog | not started | d2s.c |
| 4 Sound: env_SP.wva (567,616 bytes, **over the 0x36000 bank**), SE records 460-478, emitters 925-942, footsteps on surface 0 | not started (blocked by the bank size) | d2s.c, doa2u_stage.c |
| 5 Stage code: the effect inventory below (27 rows) | done (cyclotron.c, about 1,600 lines; compiles alone; the full link was blocked by other agents' files on 2026-12-08): every row except 22 and 27 (omitted, see the rows); `cy_boot` returns 1. Rows 16-20 need the core's `.late` ("Core changes needed") | recomp/cyclotron.c |
| 6 Danger walls: state 4 / GroundSlamType 2 on the octagon's barriers, DOA2U's damage, the electrical event | done (rollback.492): the electrical event is cyclotron.c's (`detect`); the 0xA8B10 hand edits keep +0x62 == 2 and state 4 (`d2s_danger_stage` has 0x38); 0xABAE0 approves the danger group (`d2s_danger_stage_id`), so a triggered splat on a barrier gives state 4: the event (lightning / sparks / force field, SEs 462-465, glow, fog flash) and DOA3's danger damage, which equals DOA2U's | recomp_manual.c (0xABAE0), gen hand edit 0xA8B10, cyclotron.c |
| 7 Replays (rule 10): the event state per frame | done, not yet tested in game (2026-12-22): `cy_replay` keeps DOA2U's 7-byte pack and what DOA2U holds next to it (the event clocks, the lightning's steps, each slot's seed and start), so seeks, rewinds and events that began before the replay window show as in the fight; see "Replays (rule 10)". The core's `.replay` is wired, and since 2026-12-22 it saves every live frame | cyclotron.c |
| 8 Online | off (as every imported stage) | |

**rollback.491: the gadget's aura.** The user reports that the main gadget (the
gate ring with the yellow core at z = +-6.4) lacks an aura that comes with its heat
haze. Checked against DOA2U, all as ported:

* The gate shimmer (0x23DB30): the eye (0x87AD6C / 0x8783E8) and view (0x87D214 -
  0x87AE1C) match `d2s_eye` / `d2s_target`. Within 5 of a gate the haze is drawn (host
  log: alpha 0.44). The overlay's stage-1 mask (texture 100) is now carried
  (STAGE_IMPORT_GUIDE.md 26.5), but that texture is opaque white.
* (Superseded below: 0x20 / 0x21 use 0x238310.) The barrier veils 0x20 / 0x21 / 0x1A / 0x1B (0x2383E0, 0x238220): only with |eye z| in
  5.25-7.25 and the view within 30 degrees of the x axis.
* The glow (0x23F0B0) runs only during wall events.
* Texture id 0x888 is "no texture" in DOA2U too (0x289C80).

**Resolved (rollback.491, later pass): the aura is the barrier veil 0x20.**

* 0x20's texture (128x128 DXT5) is the gold, mottled "converging" pattern in the user's
  DOA2U reference. It is UV-scrolled (-0.001, -0.002) and has a companion, 0x21 (grey
  smoke, 64x64).
* 0x19 (64x64 DXT5 yellow sparks, alpha f, always drawn) is the faint speckle round
  the core. It is drawn and correct.
* 0x10-0x18 (fire / plasma) are only UV-scrolled. No DOA2U code draws them
  (UpdateAndDraw's call list, the barrier function and the no-z-write slot were
  checked).
* **DOA2U's rule, corrected (rollback.492).** Two functions give the veils their
  alpha, and **both return in XMM0**. Ghidra's decompile drops 0x238310's return value
  (it showed a void `Cyclotron_BarrierUnused`). The disassembly of 0x2383E0 stores both
  results and draws:
  * **0x20 / 0x21** (the aura and its smoke) at fade × **0x238310**, now
    `Cyclotron_GetGoldAuraAlpha`;
  * **0x19** (the sparks) at fade;
  * **0x1A / 0x1B** at fade × **0x238220**.

  Both use t, a triangle on |BakEyeVectorZ| (0x8783E8): 0 at 5.25, 1 at 6.25, 0 at 7.25.
  That band puts the camera nearly in a gate's plane (the veils sit at z = ±6.4), where
  the flat veils are edge-on. Both also use the view's angle, asin(|view z|):
  * 0x238220 = t, times 1 under 20° and falling to 0 at 30°;
  * 0x238310 = max(1 - t, a ramp that is 0 under 20° and rises to 1 at 30°).

  So **the aura is full face-on and whenever the camera is out of the band**, and
  fades only in a side-on view from inside the band. Constants (from the xbe): 1, 6.25,
  -1, 2, 20, 30, 0.1, 57.2958.
* **The earlier reading was wrong.** Until this pass the port drew 0x20 / 0x21 with
  0x238220's alpha. That is the inverse rule: the aura showed only side-on in the band,
  which DOA3's camera seldom reaches. The rollback.491 decision ("DOA2U's rule as it
  is") and the 4.4 distance shift that followed both rested on that reading. The user
  pointed out that the aura is visible face-on in DOA2U footage.
* **Now:** `veil_alpha` (0x238310) drives 0x20 / 0x21 and `barrier_alpha` (0x238220)
  drives 0x1A / 0x1B. The centre is DOA2U's 6.25 (`BARRIER_EYE_Z`): in the right rule
  the band is where the aura fades out, so 4.4 would hide it in DOA3's side-on gate
  views. Host test: the gold aura covers the gate face-on at the round start.
* **Checked** by forcing the alpha to 1 in a test build: 0x20 / 0x21 render the gold
  aura over the core as in the user's DOA2U reference.

## The DOA2U stage

| | |
|---|---|
| STAGE_ID | `STAGE_ID_CYCLOTRON` 0x38. It is a single stage: no other id is linked to it and there are no tiers |
| Name | "THE CYCLOTRON" (0x4154D8, list in FUN_0009BE40, index 17 by FUN_0009B9E0) |
| Files | `StageFileIDs` 0x2E5 / 0x2E6 = datahdd.afs **203 / 204**: `stage_SP.xpr` 4,343,808 bytes (0x424800), `sSP_dat.bin` **15,648 bytes (0x3D20)** |
| dat vs the limit | 0x3D20 is far under 0x48000 (stock) and under the port's 0x100000 dat region (guide 5, rollback.485) |
| Ambience | `env_SP.wva` (datahdd.afs 420, **567,616 bytes**, 14 waves 0x4000-0x400D, 7 of them looped). That is 2.6 times DOA3's stage bank buffer (0x36000 = 221,184), before any footstep waves are added. See Risks |
| Callbacks | `StageDrawFuncTables[0x38]` -> 0x789520: `Cyclotron_Init` 0x23DE70, `Cyclotron_UpdateAndDraw` 0x23F1B0, `Cyclotron_Lifecycle` 0x23F060 |
| Code | 0x237030-0x23F1B0: 53 functions (UpdateAndDraw tree 27 functions / 17.5 KB), plus `Cyclotron_SetupGround` 0x143A40 |
| Registered callbacks | extra effect slot 1 `Cyclotron_DrawNoZWriteObjects` 0x23A800, slot 3 a stub (StubbedOut), slot 5 `Cyclotron_DrawWallEventEffects` 0x23F0B0 |
| Props | none: 0x6E3360 + 0x38 * 4 = 0 (checked at the right base, rollback.486; the second system 0x6E3480 is 0 too) |
| Footsteps | `GetStageSurfaceType` 0x14A4C0 has no case for 0x38: surface 0 everywhere |
| Body falls | surface 0: DOA3's default row, no second sound |
| Stage Select | DOA2U select row **17** (0x6E22A4 + 17 * 0x18): id 0x38, name sprite 0x5004C, preview sprite 0x5001F (set 5 = spStgsel.xpr, datahdd.afs 223) |
| Reverb | rooms 85 / 159 (0x6E3128 + 0x38 * 8: normal, slow motion) |
| Flyby | 0x63FC90 + 0x38 * 8 -> list 0x63FC84, count 1: script 0x5D |
| Lights / fog | stage lights 0x6C9BF8 + 0x38 * 0x140; fog row 0x6C9A18 (= 0x6C9318 + 0x38 * 0x20), the base of the fog flash; fighter lights 0x6CF4B8 + 0x38 * 0x140; win poses 0x6D4D78 + 0x38 * 0x140 |
| Stage SE row | 0x7AD248 + 0x38 * 12 = {0x15, 0x1B, 0x1B}: records 460-478 (19 scripts, 0x7AD138[0x1B] .. 0x7AD13C[0x1B] - 1), emitters 925-942 (18, 0x48 bytes at 0x79AED0 + i * 0x48) |
| Areas | one. `SubStageID` is always 0 and no transition exists. `IsStageTransitionJumpMove` 0x102190 (move 0x35) is read only as a cosmetic trigger (`Cyclotron_IsTransitionJumpActive` 0x23A700) |

### The dat

`sSP_dat.bin` has 4 section offsets: 0x10, 0x336C, 0, 0.

* **Section 0** is the ground table `{grid +0x18, wall vertices +0x30DC (32), wall
  definitions +0x325C}`, read by `Cyclotron_SetupGround`.
* **Section 1** (0x336C, 0x9B4 bytes) holds the **occluder shapes** that
  `Cyclotron_UpdateOccluderFades` 0x23A9A0 reads: `*(sec1 + 0x14 + idx * 4)`, then fields
  +0x10..+0x1C. DOA3 never reads it, but the port's fade code does, so keep it in the
  converted dat (`out_src` keeps input section 1).
* **Sections 2 and 3** are empty.

`Cyclotron_Lifecycle` message 1 (`Cyclotron_AllocWork` 0x23A8C0) carves the stage's work
areas out of the **dat buffer at +0x20000..+0x231A0**:

* the damped-sine table (0xE42B80);
* the arcs (0xE454E8, 16 x 0x9C dwords);
* the sparks (0xE42B84, 20 x 0x22 dwords).

It also points the shimmer target 0xE425A0 at the **xpr buffer + 0x480000**. The port
must allocate all of these on the host, not inside DOA3's slot regions.

## Ground

`SetupFloorAndWalls` 0x143B10, case `STAGE_ID_CYCLOTRON` -> `Cyclotron_SetupGround`
0x143A40 (0xC1 bytes, block 0 = `Ground::Data` 0xE0D690, dat section 0, entry 0).

* **Grid:** cell 0.5, height scale 1024, ref y -0.999, x and z -19.5..19.5, **79 x 79**
  cells. Wall count 0x20 (0xE0D65C); 0xE0D64C = 0.
* **Blocker for `replay_ground` (doa2u_stage.c):** the two counts are stored as
  `B8 4F 00 00 00` (`mov eax, 0x4F`), `A3 AC D6 E0 00`, `A3 B0 D6 E0 00` (`mov [moffs32],
  eax`). The replayer only knows `movss` and `C7 05` stores, so it would miss fields 7-8
  and return 0. Add an `eax` register value set by `B8 imm32` and a store for `A3 moffs32`
  (5-byte forms). The other fields are ordinary `movss` loads and stores, two of them
  stored twice from one load (min x = min z, max x = max z). The replayer already
  handles that.
* **Floor values:**
  * **0** covers the octagon (532 cells, about x -6.5..6.5, z -6..6). It is the plain
    floor -> DOA3 0.
  * **15** covers everything outside (5,709 cells). It is outside the ring -> DOA3 8,
    as on the other ports.
  * The stage has no slippery floor (5 / 6 / 9), no damage floor and no fall edge.
* **Walls (32):**
  * **24 of type 0x14** form the octagon ring at a radius of about 6.2-6.55. All are 11
    tall, so the low-wall cut does not apply (IsLowWallSplat 0x1062E0 needs < 1.2). These
    are DOA2U's danger walls: `IsFallOverWallType` 0x102480 = 0x14 / 0x15 / 0x26.
  * **8 of type 0xFE** form the outer bound at ±19. They are not walls in either game.
* **Mapping (by behaviour, guide 8.4):**
  * **0x14 -> DOA3 0xC.** 0xC is one of DOA3's danger / fall types (0xC / 0xD / 0x18), and
    it is full in `IsFullWallSplatType` 0xAB240's default branch (ids over 0x4D). It is also
    the only one of the three that DOA3's query type 2 skips (0xDC7D0 skip list, guide 8.4),
    as DOA2U's `IsWallSkippedByQuery2` 0x33BC0 skips 0x14 (the camera's query).
  * 0xFE kept.
  * No other types.
* Proposed `k_stage` area entry: `{ 0x143A40u, 0xC1u, 0, 0, 0, { { 0x14, 0x0C }, END },
  { { 15, 8 }, END } }`, `out_n` 4, `out_src { -1, 1, 2, 3 }`, `nsurf` 1, `surf { 0 }`.

## Stage Select, Random and automatic picks (rule 8)

**The guide's "14 select rows" is wrong; DOA2U has 22.** `g_abStageSelectRows` 0x6E22A4
starts with a span table that overlaps row 0's first bytes. It is read by
`SetupSelectionIDArraySpan` 0x1354A0:

* `{first, count}` pairs: span 0 {0, 16}, span 1 {16, 5}, span 2 {0, 21};
* `SelectionCount` sits at 0x6E22AA;
* the rows are 0x18 bytes from 0x6E22A4. +0xD / +0xE / +0xF are the three variants'
  ids, +0x10 is the name sprite and +0x14 the preview sprite;
* row 21 is Random (id 0xFF), appended to every list as entry 0x15.

`FUN_001357A0` (the Stage Select's init) picks span 2 for singles and span 1 for Tag and
Team (`IsTagBattle` 0x87D49D, or `NextMode` TEAM). So:

* **Singles**: rows 0-20, Cyclotron is row 17.
* **Tag / Team**: rows 16-20, the five Tag stages: 0x09, **0x38**, 0x37, 0x33, 0x36.
* **Category: both** (singles and Tag), as DOA2U offers it. On DOA3's side the stage
  needs a row in the singles list and in the Tag list (Tag starts at row 9, guide 10.5).

Random on DOA2U's Stage Select (FUN_00135700) picks uniformly among the shown entries
except Random. Cyclotron is in both lists.

Automatic picks (`GetStageIDToLoad` 0xC7C80 and the mode setups from
`SinglePlayer::InitializeGameMode` 0xCCED0):

| Mode | DOA2U pool | Cyclotron |
|---|---|---|
| Versus / CPU singles rotation, Watch single | `STAGE_ID_ARRAY_00692bd0` (21 ids, cycled by 0x8783B5, or random by `GetRandomStageTableIdx(0x15)`) | yes |
| Tag, Team, Watch Tag, Tag Time Attack (0xC7770), Tag arcade (0xC7410) | `RandomTagStages` 0x692BC8 {09, 37, 38, 33, 36, FF} | yes |
| Story (`StoryMode::Setup` 0xC6D40) | the opponent's fixed stages in `StoryModeDefs` 0x692658 + story id * 0x54 (+6 + k * 12; no 0x38); free slots (0xFF) are filled from the pool 0x692BA4 (20 ids, includes 0x38) | yes, as a filler |
| Survival | always `STAGE_ID_DANGER_ZONE` | no |
| Battle record / view | the recorded stage | as recorded |

The port adds the stage to every DOA3 pool that matches these (guide 10.6), in both
categories, and records each path in this doc once it is tested.

**The flyby (guide 10.4).** Script 0x5D (one script) comes from 0x63FC84. Copy and
renumber it as `stage_select_flyby` does.

**How DOA2U draws the stage in its menu scroll.** The test is `GameState::StateBak ==
MAIN_MENU && 0x878391 == 3`, or `IsStageSelectFlybyRunning` 0x35D70. It changes the
following:

* **Object 0x13C** (index 0x4F, through the stage work's +0x78 table) is drawn **only**
  in the menu scroll or the flyby, never in a fight (UpdateAndDraw at 0x23F21C).
* **Every fade alpha is forced to 1** in the reel: the 8 occluder fades (0x789724,
  0x789734, 0x789744, 0x789754, ...). These alphas also scale the barrier frames, the
  rotating parts, the orbiters, the orbiter arcs and the barriers, so in the reel all of
  them are drawn opaque (flag 0x700), never faded.
* **The gate shimmer never runs in the reel.** It runs only while a gate's fade alpha is
  < 1, and the reel forces it to 1.
* Without fighters there is no wall event, so none of these happen in the reel: the
  lightning, the sparks, the flashes, the glow, the fog flash or the event SE. The ambience
  scripts and every time-driven animation keep running: orbiters, arcs, rotating parts,
  elevators, UV scrolls.
* The orbiter arcs stop only while `StageAnimFrozen`.

## Effect inventory (guide 11.1)

UpdateAndDraw 0x23F1B0, per frame, in this order:

1. `Cyclotron_IsTransitionJumpActive` -> 0xE45180.
2. Reset on stage work +0x87.
3. `Cyclotron_ApplyReplayOrNetState`.
4. `Cyclotron_DetectWallEvents`.
5. `Cyclotron_UpdateFogFlash`.
6. Draw list 0x78952C (2 objects).
7. Object 0x13C (reel only).
8. Occluder fades.
9. Barrier frames.
10. Rotating parts.
11. Orbiters A and B.
12. Animated objects.
13. Draw list 0x789530 (5 objects).
14. Ring glows.
15. Spinners.
16. Orbiter arcs.
17. Barriers and force field.
18. Register slots 3 / 5 (and slot 1 at the end).
19. Pack the event state into ReplayData +0x44..+0x4A and the net buffer.
20. The event SE.
21. Decrement the timers 0xE451F0 / 0xE454D8 on live frames.

Every effect runs in fights. The menu scroll and flyby are as described above. The stage
has **no** cutscene-only effects, but the occluder fades read the cutscene state
(`InCutscene` 0x65250, cutscene id and frame) to keep objects opaque in shots.

Blend notes (rule 9):

* "additive" = `SetBlendFunc(0x302, 1)` (SRCALPHA, ONE) unless noted;
* `DrawObjectEx` flag 0x700 = opaque path, 0x400 = alpha-faded path.

| # | Effect | DOA2U functions / tables | When | DOA3 / host mechanism | Status |
|---|---|---|---|---|---|
| 1 | Static hall geometry: draw lists 0x78952C (2) and 0x789530 (5) | UpdateAndDraw | fight + reel | `d2s_draw_opaque` per id | done: list1 before the fades, list2 after the machinery |
| 2 | Reel-only object 0x13C | UpdateAndDraw 0x23F21C | menu scroll / flyby only | `d2s_draw_opaque` when DOA3's Stage Select flyby runs | done: object 0x4F (0x13C / 4) while DOA3's game mode is 1 (Stage Select reel) |
| 3 | Occluder fades: 8 entries `g_abCyclotronOccluderFades` 0x789720 (16 bytes: s16 occluder in dat section 1, alpha, min, area, always-opaque, visible); step 0.1, 1.0 on a camera cut; nearest bone `Cyclotron_NearestFighterBone` 0x2378B0, FindNearestWallForFighter 0x146230, 0x14B400 / 0x14B4D0 / 0x14B5E0 | `Cyclotron_UpdateOccluderFades` 0x23A9A0 | fight (forced 1 in the reel) | port with `d2s_occluder_clear` against dat section 1; alphas feed rows 4, 5, 6, 7, 11, 12, 20 | done: `fades_update`, `nearest_bone`; forced 1 outside live fights |
| 4 | Barrier frames 0x184 / 0x188 / 0x18C / 0x194 / 0x144, mirrored 4 ways, faded by the fade alphas | `Cyclotron_DrawBarrierFrames` 0x237B10 | fight + reel (opaque) | `d2s_draw_alpha` (0x400) / `d2s_draw_opaque` (0x700) | done: `barrier_frames` |
| 5 | Rotating parts: 0xB4 at y 2.4 (two halves, 180° apart), 0xE8 at y -1.15; far props 0x148-0x154 fixed; angle 0xE4551C advanced by the frame step 0x14BF90 | `Cyclotron_DrawRotatingParts` 0x237F30 | fight + reel | cyclotron.c; angle on live frames | done: `rotating_parts` |
| 6 | Orbiters A: 8 balls (0xE45200, 0x50 bytes each), objects 0x164-0x17C, UV scroll 0x286620, additive; pushed outward by the event through the damped-sine table (0xE42B80, `Cyclotron_BuildDampedTable` 0x2392A0) | `Cyclotron_UpdateDrawOrbitersA` 0x23E560, `Cyclotron_PushOrbitersByEvent` 0x23B0B0, `Cyclotron_StepOrbiter` 0x23AED0, `Cyclotron_OrbiterMatrix` 0x23ADA0, init `Cyclotron_InitOrbitersA` 0x23ACB0 / `Cyclotron_InitOrbiterEntry` 0x239320 (random phases 0x78A064..0x78A078) | fight + reel | cyclotron.c; additive, z-write off | done: `orbiters_a`, `orb_push`, damped table built at boot |
| 7 | Orbiters B: 8 balls (0xE44EB0), no event push | `Cyclotron_UpdateDrawOrbitersB` 0x23B220, `Cyclotron_InitOrbitersB` 0x239440 | fight + reel | cyclotron.c | done: `orbiters_b` |
| 8 | Animated machinery: 32 objects from `g_abCyclotronAnimObjects` 0x7897E0 (0x40 each: position, rotation, scale, axis, object id; speeds 0x7897A8); elevators 0xA0-0xAC (periods 0x789F08 / 0x789F88) | `Cyclotron_DrawAnimatedObjects` 0x238D80 | fight + reel | cyclotron.c reading the tables from DOA2.xbe | done: `animated` (elevators: entries 28 k = 4 and 30 k = 3, period 0.5236) |
| 9 | Ring glows: objects 0x100-0x138, additive, fading out during an event (1 - n / 60); state set up by `Cyclotron_InitRingObjects` 0x239480 | `Cyclotron_DrawRingGlows` 0x239580 | fight + reel | cyclotron.c; additive, z-write off | done: `ring_glows` |
| 10 | Spinners 0x15C / 0x160, rotating and UV-scrolled, faded by the event | `Cyclotron_DrawSpinners` 0x239E30 | fight + reel | cyclotron.c | done: `spinners` |
| 11 | Orbiter arcs: electric bolts between consecutive A orbiters and B pairs; 64 bolts in a pool (0xE42C10, 0x8C each; table 0xE45788), 9 segments, random jitter 0x78A3F8 / 0x78A3FC, culled by TestSphereVisibility, faded by alphas 0x789744 / 0x789754; segments are objects from 0x78A110 (variant per segment) faded by camera distance (0x78A128..0x78A124) | `Cyclotron_UpdateDrawOrbiterArcs` 0x23EAA0, `Cyclotron_BuildArcBolt` 0x23B7F0, `Cyclotron_AllocBolt` 0x23A040, `Cyclotron_DrawArcBolts` 0x23E8C0 (shared walker 0x2DE50), `Cyclotron_DrawBoltSegment` 0x23B580, `Cyclotron_ClearBoltPool` 0x239FC0 | fight + reel; frozen while `StageAnimFrozen`; suppressed 130 frames after a transition-jump trigger (0xE454D8) | cyclotron.c; additive; `d2s_sphere_visible`; game RNG | done: `orbiter_arcs` / `bolts_draw` (64-bolt pool, `d2s_fx_rand`) |
| 12 | Barriers and force field: UV scroll of 14 objects; barrier objects 0x20 / 0x21 / 0x19 / 0x1A / 0x1B at (0, 2.4, ∓6.4) with alpha from the camera angle (0x20 / 0x21: 0x238310; 0x1A / 0x1B: `Cyclotron_BarrierAlphaFromAngle` 0x238220); force-field objects 0, 3, 0xF scaled in z by the ramp 0xE45184 during a group-3 event; object 0x190 mirrored 4 ways; additive; sets the danger-KO flag 0x87D22C = 2 | `Cyclotron_DrawBarriersAndForceField` 0x2383E0 (0x238310 is the aura's alpha: it returns in XMM0, which Ghidra's decompile dropped) | fight + reel (alphas 1) | cyclotron.c; flag: row 22 | done: `barriers` (the KO flag: row 22) |
| 13 | No-z-write objects 0x3B, 0x3D, 0x3E (flags 0x700) | `Cyclotron_DrawNoZWriteObjects` 0x23A800 (slot 1) | fight + reel | the matching DOA3 pass, z-write off | done: drawn last in `cy_draw`, render flags 0x700 |
| 14 | **Wall-event detector** (the danger zone's trigger): a fighter with WallSplatState 4 (+0x44) or GroundSlamType 2 (+0x65) starts an event at the nearest of 30 wall points (`g_flCyclotronWallPoints` 0x789540), refined by |x| > 6 and |x| > 2.11 (jump table 0x23759C); 2 event slots (active 0xE454F0, wall 0xE454F8, timer 0xE45500 to 255, fighter 0xE45508); event length 0xE451F0 = 0x82 - newest timer; group by wall index -> SE group 0xE454EC and the hit fighter's bone 0 copied to 0xE45198 (group 1) / 0xE45188 (2) / 0xE42B9C (3) | `Cyclotron_DetectWallEvents` 0x2370D0 | fight | cyclotron.c, triggered from DOA3 Player +0x40 == 4 / +0x62 == 2 sampled before 0xA6980 / 0xA8B10 clear them | done: `detect` polls Player +0x40 == 4 / +0x62 == 2. State 4 happens since rollback.492 (the 0xABAE0 approval, row 6) |
| 15 | Fog flash: the base fog row 0x6C9A18 darkened by 2^((n - 100) * 0.01) with a camera / fighter-side distance term during an event | `Cyclotron_UpdateFogFlash` 0x237750, `Cyclotron_FogFlashDistance` 0x2375C0 | fight | `d2s_fog_override` each frame from DOA2U's row | done: `fog_flash` (k is quadratic in the distance term; formula, constants 2.0 / ±0.01 / 30 / 80 and the distance re-checked against the disassembly). rollback.493: DOA3's SetStageFog (0xBD830, `d2s_stage_fog`) put the row back after `cy_draw`, so the darkening never showed; `fog_flash` now goes through `d2s_fog_override`, which SetStageFog keeps for the frame (as Danger Zone's blackout) |
| 16 | Wall lightning: 16 arcs from the wall point to the hit fighter's bones, strips 0.035 wide, 36 segments, growing; texture 0xEAAEE4[slot], TFACTOR ramp 0xE45480; wall groups 4-6, 0xC-0xE, 0x13-0x15, > 0x1A (SE group 2) | `Cyclotron_DrawWallLightning` 0x23EDE0, `Cyclotron_BuildWallLightning` 0x23BED0, `Cyclotron_SetLightningStates` 0x23A130, `Cyclotron_DrawLightningStrips` 0x23C470, `Cyclotron_RestoreLightningStates` 0x23A320 | fight (slot 5) | cyclotron.c after the frame's last list (`d2s_late`), `d2s_bone_pos`; additive | done: `lightning`; needs the core's `.late` (below). rollback.493: drawn for the first time. The strips never reached the screen: the host took inline triangles as screen positions (now `submit_inline_tris`, guide 26.6), the texture was left CLAMP while v runs 0..36 (now WRAP), and the host draws texture x diffuse with the texture's alpha, so SRCALPHA / ONE over this texture's 0 alpha added nothing. Drawn as XYZ\|DIFFUSE\|TEX1, k in the diffuse, ONE / ONE (DOA2U's sum: alpha 1, screen += texture x k) |
| 17 | Wall sparks: 20 sparks from 5 points above the wall to the bones; texture 0xEAAD4C, timer 0xE42B78; wall groups 7-0xB, 0x16-0x1A (SE group 1) | `Cyclotron_DrawWallSparks` 0x23EF30, `Cyclotron_BuildWallSparks` 0x23CE60, `Cyclotron_SetSparkStates` 0x23A390, `Cyclotron_DrawWallSparks2` 0x23D2A0 | fight (slot 5) | cyclotron.c, `d2s_late` | done: `sparks`; needs the core's `.late` (below). rollback.493: the same three fixes as row 16 (QUADLIST through `submit_inline_tris`, the factor in the diffuse, ONE / ONE) |
| 18 | Screen flashes, full-screen XYZRHW quads, additive with TFACTOR ramps: A when 0xE45184 > 0x5A (texture 0xEAAD98[slot * 0x640], the force field), B when 0xE45480 > 0x32 (0xEAAD9C, lightning), C when 0xE42B78 > 0x1E (0xEAADA0, sparks) | `Cyclotron_DrawFlashA` 0x23E1B0, `Cyclotron_DrawFlashB` 0x23CAB0, `Cyclotron_DrawFlashC` 0x23D780 | fight (slot 5), only while 0xE451F0 != 0 | cyclotron.c screen quads | done: `flashes` (states restored afterwards); needs the core's `.late` (below). rollback.493: XYZRHW\|DIFFUSE\|TEX1 with the ramp in the diffuse, ONE / ONE; the host ignored the TFACTOR ramp, so every flash showed at full strength |
| 19 | **Glow** (post effect): `SetStageGlowParams({5, 5, 0.1, tf, 0x87D0BC})`, tf = 1 while 0xE451F0 >= 0x6F, (n - 0x50) / 30 down to 0x51, else 0; `ApplyStageGlow(1, NULL)` when tf > 0; downsample target set up in Init with {5, 5, 0.1, 1.0} | `Cyclotron_DrawWallEventEffects` 0x23F0B0, Init | fight, during an event only | host d3d8_post_glow through NOP marker 0xAE, **divisor 5** (Yozakura's is 3): shared change | done: `d2s_fx_glow(0.1, tf, 5)`; needs the core's `.late` (below) |
| 20 | Gate heat shimmer: camera within 5 of a gate (0, 0, ±6) and facing away (dot <= 0.5); strength 0.6 within 3, (5 - d) * 0.3 to 5, times the facing term and (0x3C - 0xE45184) / 60; only while that gate's fade alpha (0x789724 / 0x789734) is < 1, so never in the reel; off in Tag | `Cyclotron_DrawGateShimmer` 0x23DB30, `Cyclotron_CreateShimmer` 0x23A790; shared shimmer engine 0x27AE50 / 0x27AED0 (`g_abCyclotronShimmerConfig` 0x78A3B8) / 0x27AD70 / 0x27AD90 / 0x27ADC0 / 0x27C400 (`g_abCyclotronShimmerDrawParams` 0x78A378, texture 100), pixel shader 0x7AF5D8 | fight | new host screen-copy distortion pass (shared with Aquarium's 0x225DC7 and the cutscene stages if they are ported) | done: `gate_shimmer` on `d2s_fx_shimmer`; needs the core's `.late` (below) |
| 21 | Sound: ambience and one-shots by the stage SE scripts (records 460-478, emitters 925-942, waves 0x4000-0x400D); the event SE: records 462 (group 1), 463 (group 2), 464 + 465 (group 3) at the event's position (`GetStageSERecord`); stops 0x39E-0x3A1 on a round reset except Team intros | `Cyclotron_PlayEventSE` 0x23A580 (0x26A770 = trigger record), the d2s interpreter | fight; ambience also in the reel | d2s SE interpreter, `d2s_se_trigger`; **needs the bank (blocker)** | event SE done (`event_se`, `d2s_se_trigger`); ambience, the bank and the round-reset stops 0x39E-0x3A1 are the core's. **2026-12-12:** the gate / core hit (group 3, record 464: `If[3]` select 928 vol -54 / `Else` select 928 vol -14, each `Halt; Play; Restart[0]`; wave 0x4003 at (0.9, 2.07, -6.21)) was silent: d2s.c ran Restart while skipping the untaken If branch, so the script looped back to its If every frame and never halted in the Else branch. Restart now runs only when not skipping, as DOA2U's 0x26A100 |
| 22 | Danger-KO flag 0x87D22C = 2 while a lightning / spark / force-field flash is drawn (reset each frame by 0x14C280): a KO in that frame starts DOA2U's KO rumble (0xA9D70 -> 0xA9BC0, pattern 0x67C384; 0xA9F60) and changes the KO / GREAT text scale (0xB6640, 0xB8E90) | 0x2383E0 (0xE45184 > 0x50), `Cyclotron_SetLightningStates` 0x23A230 (0xE45480 > 0x1E), `Cyclotron_SetSparkStates` 0x23A480 (0xE42B78 > 0x1E); set before the draw gate | fight | DOA3's **0x5A25DC** = 2 (reset each frame by 0xE8180; set by X-Octagon's electrified walls 0x144660 and DOA3's Danger Zone 0x10E580); read by 0x6BDD0 (DOA2U 0xA9D70's twin: the danger-KO zoom blur) and 0x566E0 (0xB6640's twin: the KO text without its zoom-in) | done (rollback.493): `danger_ko()` at DOA2U's three conditions; confirmed in a test run (a KO during an event shows the zoom blur and the plain KO text) |
| 23 | Lights, fog, fighter lights, win-pose lights | 0x6C9BF8 / 0x6C9A18 / 0x6CF4B8 / 0x6D4D78 + 0x38 rows | fight + reel | d2s.c (`d2s_stage_lights`, `d2s_stage_fog`, fighter lights) | core (d2s.c tables); the fog flash reads the row through `d2s_tables` |
| 24 | Reverb rooms 85 / 159 | 0x6E3128 | fight | d2s area room | core |
| 25 | Footsteps on surface 0; body falls default | 0x14A4C0 default | fight | d2s footsteps (`surf { 0 }`) | done: `cy_surface` returns 0 |
| 26 | Work areas and shaders: `Cyclotron_AllocWork` 0x23A8C0 (dat buffer + 0x20000), `StageSlot_CreatePostFxShaders`, shimmer object; release on message 2 | `Cyclotron_Lifecycle` 0x23F060 | load / unload | host allocations in cyclotron.c | done: host allocations at boot, the shimmer created once at load |
| 27 | Transition-jump gate: a fighter JUMPING with move 0x35 (replay: record 0x8A7EDC + 0xE0 / 0xE2) restarts the arc suppression timer (0xE454D8 = 0x82) | `Cyclotron_IsTransitionJumpActive` 0x23A700 | fight | DOA3 has no such move here: constant 0 unless a counterpart turns up | omitted: constant 0 (no DOA3 move 0x35 counterpart) |

Not present: reflections (no slot 0 / mirror), props, particles other than the ones
above, breakables, extra areas.

### Port notes (cyclotron.c)

* **Data:** the block 0x78952C-0x78A418 of DOA2.xbe is read once at boot. Its copy also holds
  the mutable values DOA2U keeps there: the anim clocks 0x7897A8 / 0x78A3E4 and the spinner
  angles 0x78A108 / 0x78A10C. Object ids are the table offsets / 4.
* **Corrections to the rows above** (found while porting, also in the Ghidra plates):
  * orbiter angle c steps by its own speed (+0x44), not by 0x7897A0;
  * `Cyclotron_OrbiterMatrix` overwrites the work matrix: world · T(pos), rows (w, v, u),
    then rotY(+0x2C), rotX(+0x28);
  * the arc's best score starts at -1000; the angle modulus is the double 6.2831854820251465;
  * a bolt has 4 Catmull-Rom spans of 9 points (36), a spark 3 spans of 2 points, with w
    random in 0..3.96 when not paused;
  * the elevators are entries 28 (k = 4) and 30 (k = 3), period 0.5236; 0x282FD0 is a sine
    approximation;
  * the fog flash's k is quadratic in the distance term;
  * the spark and lightning builders take the chosen slot's wall in EAX and the fighter as
    the argument;
  * the flashes are one 4-vertex XYZRHW | TEX1 strip, stride 0x18.
* **Deviations:**
  * the net state and the transition jump (row 27) are omitted;
  * the flashes restore the render states they change (DOA2U leaves them set);
  * the screen size comes from the guest render target (Size at +0x10), else 640 x 480;
  * the round-reset SE stops 0x39E-0x3A1 are left to the core.
* **Frozen frames:** the arcs and sparks hold when the fight is not live, or in a replay
  with a zero time step.

### Core changes needed

1. **d2s.c `k_g`, Cyclotron's row** (line 161). Wire the late effects and the replay
   state:
   `{ 0x14, 34, -1, 0, { 0, 0 }, cy_boot, cy_draw, cy_surface, NULL, NULL, NULL, cy_late, D2S_LIST_BOTH, NULL, NULL, NULL, cy_replay },`
   * Without `.late` there are no lightning, sparks, flashes, glow or gate shimmer.
   * Without `.replay`, KO replays show no events. (Wired; until 2026-12-22 the core's save
     hook was on Lorelei's own writer 0x104090 and never ran, so no record was kept.)
   * `event` is not needed: cyclotron.c polls Player +0x40 / +0x62 itself, as DOA2U does.
2. **State 4 (+0x40 == 4) on the barriers.** DOA3's 0xA8EC0 gives it only where 0xABAE0
   approves. `d2s_fall_over_stage` follows DOA2U's 0x101B80, which leaves 0x38 out, so
   today only slams (+0x62 == 2, kept by the 0xA8B10 hand edit) start events.
   * DOA2U gives state 4 on any 0x14 wall.
   * The 0xABAE0 override should also approve the danger group for this (for example
     `d2s_danger_stage()` for 0x38).
   * Check that no fall follows: 0xA7990's generic branch.
3. **Fog:** done (rollback.493). The core does re-apply the stage fog after `cy_draw`
   (SetStageFog 0xBD830); `fog_flash` uses `d2s_fog_override`, which it keeps.
4. **Shared, unchanged:**
   * the danger-KO flag 0x87D22C (done: DOA3's 0x5A25DC, row 22);
   * the danger damage row (DOA3 doubles it);
   * the round-reset SE stops 0x39E-0x3A1.

### Hand-test checklist

Run with `DOA3_SINGLE_WINDOW=0` and `Logging=1`. The story autopilot (`DOA3_YOZAKURA_STORY=1`
with `DOA3_YOZTEST_STAGE=51`) also turns on cyclotron.c's test log: "loaded", the shimmer's
state, and a line every 600 frames.

1. **Stage Select reel:**
   * the hall draws, including object 0x13C;
   * the rotating parts, orbiters A and B, arcs, ring glows, spinners, elevators and UV
     scrolls move;
   * nothing fades.
2. **Fight, idle:**
   * the same animations run;
   * the gate frames and occluders fade when a fighter or the camera is behind them, and
     snap back on a camera cut.
3. **Gate shimmer:** with the camera within 5 of (0, 0, ±6), facing away from the gate,
   the screen ripples. It weakens with distance, and is off in Tag and in the reel.
4. **Wall event:**
   * slam a fighter into an octagon barrier (a throw or a slam);
   * expected:
     * the fog darkens and recovers;
     * the ring glows and spinners fade (1 - n / 60);
     * the orbiters A are pushed out and ring back;
     * the event SE plays (records 462 / 463 / 464 + 465).
   * By wall group:
     * groups 4-6, 0xC-0xE, 0x13-0x15 and > 0x1A: lightning to the fighter's bones, and
       flash B;
     * groups 7-0xB and 0x16-0x1A: sparks, and flash C;
     * the gate walls (0-3, 0xF-0x12): the force field stretches, and flash A.
   * The glow brightens for frames 0x82 down to 0x51.
5. **Two quick slams:** both event slots run, the newest one sets the length.
6. **Pause:** the arcs and sparks hold. Resume, and nothing jumps.
7. **KO replay:** the procedure is under "Replays (rule 10)".
8. **Next round and rematch:** no event state is carried over; the bolts and orbiters
   restart cleanly.

## Interaction rules and danger zones (rule 7)

**What the DOA2U survey covered:**

* every DOA2U function that reads the stage table 0x87CFA4 (196, decompiled and searched);
* `QueryStageBoundaryAndDangerWalls` 0x105380;
* `CheckSecondaryFallOverStage` 0x101C00;
* the wall-event dispatch FUN_0014A380;
* the stage groups below.

Cyclotron appears by name only in `SetupFloorAndWalls` and in the danger-stage group
FUN_00101B10. Its danger zone is **the octagon's 24 barrier walls (0x14)**.

| Rule | DOA2U | DOA3 | Port |
|---|---|---|---|
| A hit into a barrier gives state 4 | `ClassifyWallSplatOnWallHit` (state 4 for `IsFallOverWallType` 0x102480: 0x14 / 0x15 / 0x26) | `ClassifyWallSplatOnWallHit` 0xA8EC0 gives state 4 on 0xC / 0xD / 0x18 only where `CheckStageFallOverAllowed` 0xABAE0 or `CheckStageFallOverByMode` 0xABB80 approves | walls 0x14 -> 0xC; **done (rollback.492)**: 0xABAE0's override (recomp_manual.c) approves the current imported stage when it is in DOA2U's danger group (`d2s_danger_stage_id`). Host test: 17 wall events in 4 minutes of CPU fights, none before |
| State 4 is kept (the danger-stage group) | FUN_00101B10, from `ProcessWallSplatAndSlamEffects` 0x107B60: ids 2, 9, 0xD, 0x14, 0x18, 0x1F, 0x21, 0x25, 0x29, 0x2A, 0x31, 0x33, **0x38**, and 5 in SubStageID 1 | 0xA8B10 keeps +0x40 = 4 when 0xABAE0 approves | the gen hand edit at 0xA8C8D (rollback.487, `d2s_danger_stage`) and the 0xABAE0 approval (rollback.492) |
| GroundSlamType 2 near a barrier | 0x107B60 keeps GroundSlamType 2 on the group only near a 0x14 / 0x15 / 0x26 wall (FUN_00105030) | 0xA8B10's +0x62 == 2 switch is a jump table on ids 0x35-0x4D (0xA8DE0; 0x3B / 0x3D / 0x3E / 0x41 / 0x4D take the danger case, near-wall test FUN_000AA440 on 0xC / 0xD / 0x18). An imported id falls into the default, which **clears** +0x62 | gen hand edit at the switch (near 0xA8B4C): Cyclotron's id takes the danger case. Check that DOA3's motions set +0x62 = 2 where DOA2U's AnimDef op 0x17 does (ops 0x06 / 0x17 / 0x73 / 0x88 set 1 / 2 / 3 / 4) |
| The splat reaction | `StartWallSplatReactions` 0x107550: a normal splat (row 0), or row 5 for a side hit | 0xA7990: DOA3's close splat (0x2D3CA8) within 2.5 of the wall first, then row 0, or row 5 for a side hit. The imported id takes the generic branch (no Lorelei / HK / Azuchi fall) | as is; the close splat is DOA3's own (guide 8.5) |
| Danger damage, state 4 | 0x107550 -> pending 0xDF38C8: thrown AccumulatedThrow * 0.1601 + 4 (0x6A8020 / 0x6A8024), hit 10 (0x6A802C) | 0xA7990 -> 0x9B2440 from table 0x2D3B60 row `DAT_005A27FC`, which 0x87770 always sets to **2**: thrown * 0.1601 + 4, hit 10 | DOA3's own, no change. **Correction (rollback.492):** row 2 is {0.1601, 4, 10, 10}, DOA2U's values (0x6A8020: 0x3E23F141, 4.0, 10.0, 10.0). Row 3 is the doubled one. This note said DOA3 deals double; it does not |
| Danger damage, GroundSlamType 2 | FUN_00107170: types 2 / 3 dmg * 0.1601 + 4 (type 1 * 0.3201 + 8, type 4 20) | 0xA6980 (+0x62 == 2): dmg * table row 2 (0.1601 + 4) | DOA3's own, no change (row 2 is DOA2U's values, above) |
| The electrical event (effects, SE, glow, fog, KO flag) | `Cyclotron_DetectWallEvents` and the rows 14-22 above | none (DOA3's own danger stages have their own code) | cyclotron.c |
| No fall over the wall | `IsStageFallOverWallAllowed` 0x101B80 excludes 0x38; FUN_00101C70 excludes it | 0xA7990's fall branches are per DOA3 id | nothing to do; check that no fall happens |
| Secondary fall group | `CheckSecondaryFallOverStage` 0x101C00 excludes 0x38 | 0xABB40 (wall throws) / `d2s_secondary` | nothing |
| Boundaries | `QueryStageBoundaryAndDangerWalls` 0x105380: no case, only the generic branches 1 and 2. No fall edges, no move-dependent boundaries | 0xAA8C0 | `d2s_move_bounds` returns 0 |
| Per-stage wall events | FUN_0014A380: no case | | nothing |
| Damage / slip floors | none (floor 0 / 15) | | nothing |
| Camera wall query | `IsWallSkippedByQuery2` 0x33BC0 skips 0x14 | 0xDC7D0 skips 0xC | matched by the 0xC choice |

## Replays (rule 10)

### DOA2U (Ghidra, DOA2.xbe)

* **The record.** `Cyclotron_UpdateAndDraw` 0x23F1B0 packs 7 bytes into **ReplayData +0x44..+0x4A** in INTRO / FIGHT / KO (and OVER 1-3). It packs after the barriers and before the event SE and the live frame's decrement of 0xE451F0:
  * +0x44 slot 0's timer;
  * +0x45 slot 0's active / wall / fighter bits;
  * +0x46 slot 1's timer;
  * +0x47 slot 1's bits and the bolt gate 0xE45514;
  * +0x48 0xE45510;
  * +0x4A the event length 0xE451F0.

  The same 7 bytes go into the net stage-state buffer.
* **Playback.** `Cyclotron_ApplyReplayOrNetState` 0x23A930 sets `g_dwCyclotronStateFromRecord` 0xE45518 in REPLAY (or OVER sub-phase 4). It decodes the played record DAT_008a7edc +0x44 with `Cyclotron_DecodeEventState` 0x237030. With that flag set, the detector 0x2370D0 neither ages the slots nor detects. The live-frame decrement of 0xE451F0 is off in replays.
* **The replay's start.** ResetStageFrameFlags 0x14C280 sets StageWork +0x87 when the state turns to REPLAY. Cyclotron's UpdateAndDraw then clears only 0xE451F0, 0xE454D8 and the three event clocks 0xE45184 / 0xE45480 / 0xE42B78. `Cyclotron_Init` 0x23DE70 is the stage table's init, which StageWorkReset runs at a load and not on +0x87. So the orbiters, rings and bolts go on.
* **Backwards** (g_bReplayPlayBackwards 0x8A7ED4):
  * the detector does not set the SE group or positions;
  * the lightning's angle steps reverse (0x23BED0);
  * the UV scrolls of 0x23E560 / 0x23B220 / 0x2383E0 reverse.
* **Not recorded:**
  * The three event clocks are derived each frame from the slots, and each holds its last value.
  * The lightning (0x23BED0) and the sparks (0x23CE60) are built from Random and the fighter's bone 0 at the event's first frame (clock == 0x46).
  * The lightning's angles step once per draw.

  So DOA2U's replay can show stale arcs after a seek, or for an event that began before the replay window.
* The other replay globals: Stage_IsReplayPlayback 0x18E360, Stage_IsLiveBattleNotReplay 0x14F0A0, 0x8A7BE1 and 0x8A7C92 are not read by Cyclotron's code. DAT_008a7edc is read by 0x23A930 and by the transition-jump test 0x23A700 (+0xE0 / +0xE2), which is not ported (row 27).

### The port (cyclotron.c, 2026-12-22)

`cy_replay` writes D2S_REPLAY_BYTES (32) per record:

| Bytes | What |
|---|---|
| 0-6 | DOA2U's pack. Byte 6 is 0xE451F0 before the decrement (`s_n_pack`), as DOA2U's |
| 7 / 8 / 9 | the clocks 0xE45184 / 0xE45480 / 0xE42B78 |
| 10 | the lightning's steps since its build |
| 11 | 1 = written |
| 12-15 | each slot's seed (u16) |
| 16-23 / 24-31 | slot 0's / slot 1's start (bone 0 x, z; floats) |

* **The save runs after `cy_draw` but before `cy_late`.** `cy_late` is DOA3's flush hook, so the record holds clocks 8 / 9 and the steps as `cy_late` finds them in that frame.
* **The detector draws a slot's seed and start.** It does this when an event begins, in a live fight. The lightning and the sparks are built from them with their own LCG (Random's formula). DOA2U samples bone 0 in the extra effect of the same frame.
* **When the arcs are rebuilt.** They are built at clock 0x46 and whenever they were not built from their slot's event. In the fight that never happens: the newest lightning event is always the picked slot's. In a replay it covers a first record in the middle of an event, a seek and a rewind.
* **The replay's angles come from the record.** They are the angles at the build plus the recorded steps (0 at clock 0x46). There is no per-draw stepping in a replay.
* **The sparks' texture-row flicker** is drawn again once per played record (0x5CD558 changes), not once per draw.
* **The replay's start** (the core's reset) clears only DOA2U's +0x87 clocks. A round's or a load's reset still runs the whole Init.
* **When the replay ends,** the event slots and clocks are cleared, so no replayed event goes on into the result or the next round.
* **Backwards:**
  * the UV scrolls reverse;
  * the detector's SE group and positions are skipped.
* **Kept as DOA2U:**
  * the orbiters, rings, rotations, elevators and arc bolts run on the time step (signed, so they turn back when rewinding);
  * the danger-KO flag (0x5A25DC) is set in replays too, so the replayed KO looks as it did.
* **Event SEs** are suppressed by the core in replays (`d2s_se_trigger`). DOA2U plays them from 0x23A580, because its detector sets the group in replays too. Here the detector sets the group once per played record and not backwards, so if the core lets replay SEs through, they will not play twice.
* **Not ported:** the network half.

### Test (in game)

1. Fight on Cyclotron. In one round, throw the opponent into:
   * a gate wall (force field, flash A);
   * a side wall near |x| > 6 (sparks);
   * a corner (lightning).

   Put two of the hits close together, so that both slots run.
2. KO the opponent within about 5 s of the last event, and watch the KO replay:
   * each event's lightning, sparks, force field, screen flashes, glow and fog flash come at the frames they came in the fight;
   * the arcs have the same shapes, and they twist at the fight's rate during the slow-motion start;
   * there is no flicker of a rebuilt arc on repeated records.
3. KO the opponent while an event is still running, so that the replay window starts mid-event. The arcs must show from the replay's first frame, not after a delay and not stale.
4. Hold the rewind button through an event:
   * the arcs untwist;
   * the barrier UV scrolls run backwards;
   * nothing re-triggers.

   Release it and play on.
5. After the replay:
   * no event is left in the result screen;
   * the next round starts clean (the fog is back, no glow).

With the test switch d2s_test() (DOA3_YOZAKURA_STORY, which also takes screenshots; Logging=1, DOA3_SINGLE_WINDOW=0), the core logs "the KO replay starts" and the played record twice a second. Each record should say "kept".

## Risks and open questions

1. **The sound bank is too big (blocker).**
   * env_SP.wva alone is 567,616 bytes. DOA3's stage slot buffers are 0x36000 (0x946320, 0x97C320).
   * `build_se_bank` refuses it ("over DOA3's 0x36000").
   * The fix is shared: give imported stages host-allocated bank buffers of the needed size, and point DOA3's slot (0x2D3E80[4] / [5] and whatever reads 0x946320 / 0x97C320) at them.
   * Dropping or resampling waves would break "the same sounds".
2. **`replay_ground` (blocker, small):** it needs the B8 / A3 stores (above).
3. **Glow divisor (shared):**
   * Done: `d3d8_post_glow_div` takes the divisor (targets 1440 / div x 480 / div). Cyclotron uses a fifth.
   * The 0xAE marker carries threshold and TFACTOR in 8 bits each. Bits 16-23 are free for the divisor.
   * tf varies per frame (0..1 ramp).
4. **Danger damage parity:** DOA3 doubles it (above). The user must decide.
5. **+0x62 == 2 in DOA3's motions:** does DOA3 set it where DOA2U's op 0x17 sets GroundSlamType 2? Check with a slam near a barrier. If not, only state 4 triggers the event.
6. **The danger-KO flag 0x87D22C:** answered (rollback.493). DOA3's counterpart is 0x5A25DC (row 22). DOA2U's readers are a slow motion with a zoom blur (0xA9D70: 3 extra vblanks a frame, screen layer {scale 1.02, alpha 0xDC}) and the KO text scale (0xB6640); DOA3's 0x6BDD0 / 0x566E0 do DOA3's version.
7. **The shimmer:**
   * the engine (0x27AE50 family, pixel shader 0x7AF5D8) is new to the port;
   * it needs a screen copy and a distortion pass on the host;
   * it can ship after the rest, but it is DOA2U behaviour (rule 4).
8. **Bones:** the lightning, the sparks and the fades read DOA2U bone positions (0x8793F0, 0x80 floats per fighter: bone 0 and others). They need DOA3's bones mapped to DOA2U's indexes via `d2s_bone_pos`. Check which bones FUN_0023BED0 / 0x23CE60 / 0x2378B0 use.
9. **0x87D0BC**, the 5th glow value, is answered (rollback.493): not a visual parameter. `CreateGlowTargets` 0x275BE0 reads only {div x, div y, +0x7C threshold 0.1, +0x80 tf} and writes the targets' size back into slot 5. The bright pass takes 0.1 as c0 (0x274D70), and `CompositeGlow` 0x2761F0 adds the blurred target x TFACTOR(tf) at MODULATE2X (ApplyStageGlow level 1), ONE / ONE: what d3d8_post_glow does. The strong wash at an event's start is DOA2U's flash plus glow.
10. **The DOA3 id, dmy.bin bank entry, select rows and pools** are the coordinator's to assign. Other stages are being researched in parallel.

## Implementation plan (ordered)

1. **Shared core:**
   * `D2S_COUNT` + 1 and a `k_stage` entry (above);
   * `replay_ground` B8 / A3;
   * a larger stage SE bank for imported stages (host buffers);
   * the glow divisor in `d3d8_post_glow` and the 0xAE marker.
2. **Files, id, T: names, file row, dmy.bin bank:** load to the ring with no stage code, and check ground and walls against the dat dump (79 x 79, 32 walls).
3. **Stage Select:**
   * row 17 in the singles and Tag lists (sprites 0x5004C / 0x5001F);
   * flyby 0x5D;
   * Random;
   * the automatic pools from the table above;
   * reverb, lights and fog.
4. **Sound:** the bank, the SE interpreter rows (460-478 / 925-942), and footsteps on surface 0.
5. **cyclotron.c, the hall (rows 1-13):**
   * the draw lists, fades, barriers, rotating parts, orbiters, arcs, animated machinery, ring glows, spinners and no-z-write objects;
   * the reel rules (object 0x13C, alphas forced to 1).
6. **Danger walls:**
   * the 0xABAE0 override;
   * the 0xA8B10 hand edit;
   * the damage row per the user's decision;
   * the detector (row 14) on DOA3's +0x40 / +0x62.
7. **The event (rows 15-22):** fog flash, lightning, sparks, flashes, glow, event SE, KO flag.
8. **Replays** (above).
9. **The shimmer** (row 20).
10. **Rule 8 / 9 checks** in every mode and the reel, then hand tests against DOA2U.

**Effort:** about 8-12 working days.

* The hall effects are many but simple, about 3 days.
* The event effects need bone mapping and strip and quad drawing, about 3 days.
* The danger-wall hookup and its checks against DOA2U take about 1-2 days.
* The shared bank and glow changes take about 1-2 days.
* The shimmer pass takes 1-2 days.

## Shared-function notes for the coordinator

* **DOA2U select rows:** 22, not 14.
  * The header at 0x6E22A4 is a span table read by 0x1354A0, with `SelectionCount` at 0x6E22AA.
  * Singles = span 2, rows 0-20. Tag / Team = span 1, rows 16-20 (ids 09, 38, 37, 33, 36).
  * Row 21 = Random.
  * Guide 3 / 10 and its tables say 14.
* **DOA2U stage pools** (`GetStageIDToLoad` 0xC7C80):
  * singles rotation 0x692BD0 (21 ids);
  * Tag 0x692BC8 (FF-terminated);
  * Story fixed stages `StoryModeDefs` 0x692658 + id * 0x54 (+6 + k * 12), free slots filled from 0x692BA4;
  * Survival = Danger Zone.
  * Useful for every stage's category.
* **`replay_ground`** must handle `mov eax, imm32` + `mov [moffs32], eax` (Cyclotron_SetupGround 0x143A40). Other setup functions may use it too.
* **SE_BANK_MAX 0x36000** blocks Cyclotron's bank (567,616 bytes). Other DOA2U env banks may be over it as well.
* **d3d8_post_glow** needs a divisor parameter (Cyclotron 5, Yozakura 3).
* **DOA3 0xABAE0's plate** says "over-the-wall fall". It is really DOA3's danger-wall group, the counterpart of DOA2U FUN_00101B10 (0xA8B10 keeps state 4 when it approves). Whether a fall follows is decided by 0xA7990's per-stage branches.
  * Koku An uses it for its fall, through the Lorelei branch.
  * Danger stages use it through the generic branch.
  * Not rewritten (shared).
* **DOA2U FUN_00101B10** (the danger-stage group: 2, 9, 0xD, 0x14, 0x18, 0x1F, 0x21, 0x25, 0x29, 0x2A, 0x31, 0x33, 0x38, and 5 in SubStageID 1) is not named or plated. Every danger stage's port needs the 0xABAE0 approval and the 0xA8B10 +0x62 edit.
* **DOA3 0xA8B10's +0x62 == 2 switch** covers ids 0x35-0x4D only (table 0xA8DE0). Imported ids clear +0x62, so a shared hand edit should take a "danger stage" bit from d2s.c instead of a per-stage one.
* **`DAT_005A27FC` = 2** (set in 0x87770) doubles DOA2U's danger damage on every imported danger stage. Decide once for all.
* **The danger-KO flag 0x87D22C** is set by Biolab (0x172CD0 / 0x173024 / 0x173189), Danger Zone (0x188D90), Ray House (0x1CBBAC), 0x261F80 and Cyclotron. Its DOA3 mapping is 0x5A25DC = 2 (STAGE_IMPORT_GUIDE.md section 27.3). Cyclotron, Danger Zone, Biolab and Ray House set it (rollback.493); 0x261F80 is Crimson's, which has no port yet.
* **Koku An mapped DOA2U 0x14 to DOA3 0x18.**
  * DOA2U's camera query skips 0x14 (0x33BC0).
  * DOA3's (0xDC7D0) skips 0xC but not 0x18.
  * So Koku An's walkway panels may now block the camera where DOA2U's did not. Worth a check.
* **The shimmer engine** (0x27AE50 / 0x27AED0 / 0x27ADC0 / 0x27C400) is shared with:
  * Aquarium (`Aquarium_CreateShimmer` 0x225DC7);
  * the desert and truck cutscenes;
  * 0x1F0F40 and 0x2490F0.
  * One host pass would serve all of them.
* **Stage work carved from the dat buffer** (Cyclotron at +0x20000) may be done by other stages' Lifecycle functions too. Ports should allocate on the host.

## Tag jump-in (rollback.492)

DOA2U's Tag jump-in row for this stage (`g_abTagJumpInRows` 0x6AD790, stage 0x38): radius
5.8, 18 points at 0x6AD590. In a Tag fight, the incoming fighter jumps in from the point nearest
DOA3's aim. The core copies the row into DOA3's table under the stage's DOA3 id
(`tag_jumpins`, d2s.c; STAGE_IMPORT_GUIDE.md 27.1). Before this the jump-in used DOA3's
wall fallback: 0.6 outside the nearest wall, at floor + 3.

## Offscreen buffers and bloom (2026-12-23)

The rule for every stage is STAGE_IMPORT_GUIDE.md section 29. On this stage:

* **Offscreen buffers** (Xbox size x Reflection resolution):
  * The gates' shimmer target, 360 x 240 (params 0x78A3B8).
* **Bloom**: DOA2U's {div 5, threshold 0.1, TFACTOR the event's 0..1 ramp}, only during a wall event (0x23F0B0). Ported.
