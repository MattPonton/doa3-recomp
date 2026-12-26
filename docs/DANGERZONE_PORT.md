# Danger Zone (DOA2 Ultimate) as a DOA3 stage: research notes and status

Follows [STAGE_IMPORT_GUIDE.md](STAGE_IMPORT_GUIDE.md) and the shape of
[KOKUAN_PORT.md](KOKUAN_PORT.md). The stage code is implemented in `src/game/recomp/dangerzone.c`
(2026-12-08; see the Status table, the inventory's State column and the hand-test checklist).
Every DOA2U function named below is named and commented in the DOA2.xbe Ghidra project with the
prefix `DangerZone_`. DOA3's own Danger Zone functions are named with the prefix `DangerZone3_` in
Default.xbe. Shared functions were left alone; see the last section.

The stage is a square boxing ring with explosive side panels. It rides an elevator platform down
through a building: the shaft, the floors going past, the lights and the fog all change on a
clock of about a minute. A fighter hit or thrown into a side, or slammed down next to one, sets
off the nearest panel. The explosion does extra damage, darkens the scene, shakes the camera and
wobbles the ring.

## Status

| Step | State | Where (planned) |
|---|---|---|
| 1 Files, T: names, DOA3 id (coordinator assigns one from 0x4E-0x5D; 0x57 and 0x58 are taken), file row | done (rollback.486, shared-core pass): DOA3 id 0x52, select row 0x15 (singles and Tag), dmy.bin bank 35, dip switch DangerZone2U, skeleton dangerzone.c (dz_) with boot returning 0 (the stage stays off until it draws); STAGE_IMPORT_GUIDE.md 22 | d2s.c, doa2u_stage.c |
| 2 Ground: one area, 131 x 131, 24 walls (converter) | done (rollback.486): k_stage row; host test 2026-12-08: 131 x 131, 24 walls; dat 271,264 (sections 0-9); bank 665,572.  | doa2u_stage.c (k_stage entry) |
| 2b The dat: 11 sections, 10 of them read by the stage code (`out_src[8]` was too small) | done (shared core: `out_src` 10) | doa2u_stage.c |
| 3 Stage Select: DOA2U entry 16, sprites 0x50040 / 0x50011, flyby script 449; singles and Tag | shared core (d2s.c's generic Stage Select art and flyby, row 0x15, D2S_LIST_BOTH) | d2s.c |
| 3b Reverb rooms 36 / 110; lights, fog | rooms: shared core; lights and fog: dangerzone.c (lights_frame / light sets on every list, fog_step applied to the stage's draws; the fighters' side needs k_g wired, Status 11a) | d2s.c, dangerzone.c |
| 4 Sound: env_DS.wva has 28 waves and 613,012 bytes; SE row {2, 3, 3}: records 38-65, emitters 40-88; surface 4 | bank: done in the shared core (limit 0xC0000); the stage's SE calls: done in dangerzone.c (stage_se, lift_step, lift_sounds, parts D, the explosion; emitter stops through the records that select the emitter, `em_stop`) | doa2u_stage.c build_se_bank, d2s.c, dangerzone.c |
| 5 Stage code: the effect inventory below (26 rows) | **done** (2026-12-08): every fight effect ported, dz_boot returns 1 (behind the DangerZone2U dip switch); left out: the intro dust / rumble (flyby and cutscene only), the draw-into-target glow and the camera shake (core gaps, below) | dangerzone.c |
| 6 Props | none: 0x6E3360 + 0x09 * 4 = 0 (checked at the right base, rollback.486; the second system 0x6E3480 is 0 too) | |
| 7 Danger zones: the explosive side walls (hit / throw into a side, slam next to one) | done in the shared core: `d2s_danger_stage` (DOA2U's group 0x101B10 has 9) in the 0xA8B10 edits, and since **rollback.492** in the 0xABAE0 override (`d2s_danger_stage_id`; before it the approval was missing, so a side hit never gave state 4 and only a slam set off a panel). DOA3's own Danger Zone rule does the gameplay, with DOA2U's damage values (0x2D3B60 row 2). Host test: 6 panel explosions (record 62) in 4 minutes of CPU fights | recomp_manual.c (0xABAE0, 0xA8B10), doa2u_stage.c |
| 8 Fall edges / move boundaries (0x105380), secondary group (0x101C00) | none: Danger Zone has no case in any of them | |
| 9 Replays (rule 10): the stage in DOA3's KO replay | **reworked 2026-12-22** (the core's save never ran before that day, so the first version was untested): each record is the frame's start state and what came into it; a played record re-runs the update once, a jump re-syncs, the fight's state is kept across the replay. See "Replays (rule 10)". Not tested in game yet | dangerzone.c (`dz_replay`, `rp_*`, dz_draw); k_g row 0x15 has `replay = dz_replay` |
| 10 Online, Survival items, Survival panel blink | off (out of scope) | |
| 11 Core changes asked for (not made: outside this stage's files) | rollback.488: (a) done (k_g row wired) and (c) done (d2s_fx_shake); (a) k_g row 0x15's `fog`, `fighter_lights`, `late` and `replay` fields: wired (seen 2026-12-22). Still open: (b) a draw-into-target glow (DOA2U 0x2768A0 with a callback; `d2s_fx_glow` is a threshold glow only); (c) a camera shake (StartCameraShakeEvent 0x6F88A8); (d) the danger-KO flag 0x87D22C (done, rollback.493: DOA3's 0x5A25DC = 2 in explosions_step at 0x188D90's three sets; STAGE_IMPORT_GUIDE.md 27.3); (e) emitter-level SE stop / volume (`em_stop` maps to records); (f) a material colour per queued draw (the lamps' chasers set the ambient on shared objects); (g) `obj_ambient` and `em_stop` into d2s_fx | d2s.c, d2s_fx |

## The DOA2U stage

| | |
|---|---|
| STAGE_ID | `STAGE_ID_DANGER_ZONE` 0x09 |
| Files | `StageFileIDs` 702 / 703 = datahdd.afs **164 / 165**: `stage_DS1.xpr` 5,382,144 bytes (0x522000), `sDS1_dat.bin` 402,772 bytes (0x62554) |
| Ambience | `env_DS.wva` (datahdd.afs 410, **613,012 bytes, 28 waves**, Xbox ADPCM 0x69) |
| Callbacks | `StageDrawFuncTables[9]` (0x6E2F78 + 9 * 4) -> 0x6F2ED8: `DangerZone_Init` 0x18D020, `DangerZone_UpdateAndDraw` 0x18D310, `DangerZone_Lifecycle` 0x18A870 |
| Code | 0x17CD00-0x18D900: 138 functions, 68.6 KB (UpdateAndDraw's call tree is 129 functions / 61.4 KB; Init's is 38 / 13.8 KB). Koku An's was 82 functions. |
| Props | none: 0x6E3360 + 0x09 * 4 = 0 (checked at the right base, rollback.486; the second system 0x6E3480 is 0 too) |
| Footsteps | `GetStageSurfaceType` 0x14A4C0 case DANGER_ZONE -> 0x1824C0 (shared, misnamed `StageProps_Count4`): always surface 4 |
| Stage Select | DOA2U select entry 16 (0x6E2424: +0xD..+0xF = 09 09 09, name sprite 0x50040, preview 0x50011) |
| Reverb | rooms 36 / 110 (0x6E3128 + 9 * 8); `GetStageSlowMotionReverbRoom` 0x14A140 has no Danger Zone case |
| Flyby | 0x63FC90 + 9 * 8 -> list 0x63FC30, 1 script: **449** |
| Stage SE row | 0x7AD248 + 9 * 12 = {2, 3, 3}: records 0x7AD138[3]..0x7AD13C[3] - 1 = **38-65** (28), emitters 0x7AD1C0[3]..0x7AD1C4[3] - 1 = **40-88** (49) |

### One area, no linked stages

* `SetupFloorAndWalls` 0x143B10 -> `FUN_00140ED0` (0xC0 bytes; Yozakura's 0x140FA0 follows
  it). It writes only `Ground::Data`, from dat section 0, and sets 0xE0D64C = 0 (no
  `Ground::OtherData`). There is no `SubStageID` and no `TransitionID`. It is a single-area stage
  of the Yozakura kind (guide 3.3).
* **STAGE_ID 2 (`STAGE_ID_SURVIVAL_ITEMS`)** is a companion stage id with its own files:
  `stage_DS2.xpr` / `sDS2_dat.bin` (datahdd.afs 184 / 185, 2,287,616 / 331,852 bytes). Its draw
  row 0x6F8920 is {0x4BA60 StubbedOut, 0x18D900 SurvivalItems_UpdateAndDraw, 0x18D970
  SurvivalItems_Lifecycle}. It is not a tier: it holds the Survival mode's item pick-ups. DOA2U
  reaches it through 0x14C1C0 / 0x14C1F0 / 0x14C220 / 0x14C250, on stage 9 in Survival only
  (0x268310 / 0x268320 / 0x268D00 / 0x268350). It is a mode feature, so it is out of scope.
* In DOA2U, **Survival is always fought on Danger Zone**:
  * 0xCE050 picks stage 9 for Survival with BattleOutcome NONE, or when online;
  * 0xC7B40 fills `StoryModeStageList` with Danger Zone for Survival;
  * 0x131470 forces stage = Danger Zone after a CSS load (Survival / online).

  DOA3 has its own Survival stage choice. Whether the imported Danger Zone joins DOA3's Survival
  pool is a user decision (rule 8), not a DOA2U rule to copy.

### The dat, and the 0x48000 limit

The raw dat has a 12-entry offset table at 0 (the last entry is 0) and **11 sections**:

| Section | Offset | Size | Read by |
|---|---|---|---|
| 0 | 0x30 | 34,828 | the ground (sub offsets 0x18 grid / 0x862C wall vertices / 0x874C wall definitions / 0x880C end) |
| 1 | 0x883C | 214,640 | 91 (0x5B) keyframe curves: `FUN_0014AAC0(0xE21DF8[slot], 0x5B, 1)` in Init |
| 2 | 0x3CEAC | 5,876 | occluder spheres: `DangerZone_ProcessOccluderFades` 0x183B90 (dat +0x8) |
| 3 | 0x3E5A0 | 720 | animated parts A: `DangerZone_InitAnimatedPartsA` 0x18CC40 (dat +0xC, 4 descriptors of 0xB4) |
| 4 | 0x3E870 | 12,480 | animated parts B: `DangerZone_InitAnimatedPartsB` 0x18CD70 (dat +0x10, 4 blocks of 0xC30) |
| 5 | 0x41930 | 752 | animated parts C: `DangerZone_InitAnimatedPartsC` 0x18CA90 (dat +0x14) |
| 6-9 | 0x41C20, 0x41E10, 0x42000, 0x421F0 | 496 each | animated parts D, one per side: `DangerZone_InitAnimatedPartsD` 0x18CDE0 (dat +0x18..+0x24) |
| 10 | 0x423E0 | 131,444 | **Survival only**: the stage SE init 0x269290 reads dat +0x28 when `FUN_000C38D0` (IsSurvival) |

* The part descriptors (sections 3-9) are written at run time: Init clears fields inside them.
  So the port's copy of the dat must be writable and must be re-read (or re-cleared) at each Init.
* The converted dat keeps everything but the walls' y. Section 0 becomes 16 (header) + 34,322
  (grid) + 2 (pad) + 16 vertices * 8 + 24 walls * 8 = 34,660 bytes. With all 11 sections plus the
  LNK header (16 + 4 * 11) it is about **402,620 bytes (~0x624BC)**. Without section 10 it is
  about **271,200 bytes (~0x42360)**.
* `StageDef.out_src` is `int8_t[8]` (doa2u_stage.c), so the converter cannot write the 10 or 11
  sections the stage reads. **Shared-core change: grow `out_src` to 12** (or give the port its
  own section map).

**What the 0x48000 limit really is** (guide 5 left this open):

* `AllocateMemory` 0x8AA00 gives each stage slot's dat buffer `[1][slot * 3]` (0x5A0D74 for slot
  0) a VirtualAlloc of **0x88000** (557,056 bytes).
* `[1][slot * 3 + 1]` (0x5A0D78) = that buffer + 0x48000 is the slot's DOA3 stage work area.
  Every reader of it (the per-stage dispatch 0xE8290, `DrawCurrentStage` 0xE8590, and
  `HandleStageDataLoaded`'s 0x16FB70) is a DOA3 stage's own code.
* `ProcessStagePreloadStep` 0x840D0 writes 0x48000 to 0x5B1DD0. That is only a copy size, used by
  0x83EC0 when a copy destination is set. For the dat the destination 0x5B1DCC is 0, so nothing
  is copied and nothing is capped.
* `LoadFile` 0x85C40 reads the whole file in 0x800-byte sectors, with no cap.

So 0x48000 is where a DOA3 stage's work area starts. An imported stage never uses that area: its
host code allocates its own work. **The real limit is 0x88000 per slot.** Danger Zone's converted
dat (~0x624BC) fits. The xpr slot is 0x700000 (allocated in 0x17B8D0, 0xE00000 for two slots), so
5.4 MB fits too.

Note: DOA2U's Lifecycle carves 8,000 bytes of work at **xpr + 0x522010**, just past the end of
the 0x522000-byte xpr, and more from `StageDataAddresses[slot][2]` (0x87D08C, stride 0x14). The
port must allocate these itself (host heap).

## Stage Select

* **Entry.** DOA2U's select list is `g_abStageSelectRows` 0x6E22A4: span pairs `{first entry,
  count}` at the start, then 0x18-byte entries (+0xD..+0xF the stage id for variations 0-2, +0x10
  the name sprite, +0x14 the preview sprite). Danger Zone is **entry 16** at 0x6E2424: ids 09 09
  09, name 0x50040, preview 0x50011 (sprite set 5 = spStgsel.xpr).
* **Category: singles and Tag (both).** `FUN_001357A0` (the list setup, called from Init 0x1396FC
  and three menu paths) picks span 2 unless Tag or Team battle, then span 1, and
  `SetupSelectionIDArraySpan` 0x1354A0 builds the list (+ entry 0x15, Random):
  * span 2 = entries 0-20 (singles, Danger Zone is the 17th);
  * span 1 = entries 16-20 (Tag and Team battle: Danger Zone **first**, then ids 0x38, 0x37, 0x33,
    0x36);
  * span 0 = entries 0-15 is not used by this path.

  Danger Zone goes in both of DOA3's lists (DOA3's builder 0xCD620: singles from row 0, Tag
  from row 9).
* **Flyby.** `GetStageScrollCameraScript` 0x35E00 reads 0x63FC90 + 9 * 8 = {0x63FC30, 1}: one
  script, **449**. Port it with `stage_select_flyby` as for the others, opcodes renumbered (guide
  section 9 step 4).
* **How DOA2U draws the stage in its menu scroll** (DangerZone_UpdateAndDraw 0x18D310):
  * In `GAME_STATE_MAIN_MENU` with 0x878391 == 3 and `FUN_0006A7E0` false, when the camera's
    state is **not** 3 (the flyby), it sets 0xE23850. The next frame then re-runs
    `DangerZone_Init`. So the stage is held at its Init state until the flyby camera runs. Each
    reel starts from a fresh Init.
  * Init starts the clock at **2094** (not 330) in the menu, flyby, training, a cutscene and later
    Survival fights. The reel therefore shows the descent from that point: past the light-set
    changes at 200-530 and into the fog window 820-1060 later in the cycle.
  * Fighters are not shown. The occluder fade (0x183B90) then tests the camera against (0, 1, 0),
    the ring's centre, so objects between the camera and the ring centre still fade. That is
    DOA2U's reel behaviour: keep it.
  * The intro dust burst (`DangerZone_ProcessIntroDust` 0x18A410) fires at frame 0x1B3 only in
    the flyby or cutscene 0x9B. The panel trigger needs a fighter state, so no explosion happens
    in the reel.
  * When the camera cuts or resets (stage work +0x87), the darkening 0xE22730 is cleared and the
    explosions stopped (0x188D50).
  * The stage SEs run (0x183830, records via 0x269870).

## Ground

* **Setup:** `FUN_00140ED0`, one area.
  * Cell 0.25, height scale 1024, ref y -0.091.
  * x and z -16.25..16.25: **131 x 131** cells (0x83).
  * 0x18 = **24 walls**, 16 wall vertices.
* **Floor values** (high nibble of the cell's second byte):

  | DOA2U value | Cells | Where | DOA3 |
  |---|---|---|---|
  | 0 | 1,936 | the ring: an octagon, x / z within -5.75..5.75 | 0 |
  | 15 | 15,225 | outside the ring | 8 (as DOA3's own Danger Zone, sDZ2_dat: 0 in the ring, 8 outside) |

  There is **no damage floor** (7). Guide 3.3's "Damage floors (Danger Zone)" is wrong for this
  stage: its danger is the walls. DOA2U's engine handles floor 7 in `FUN_00107170`, but no cell
  here has it.
* **Walls** (DOA2U type -> DOA3, by behaviour):

  | DOA2U | Count | What | DOA3 | Why |
  |---|---|---|---|---|
  | 0x14 | 4 | the four sides at ±6, 6.61 long. Their top y is 4.0 over ground ~1.03, so ~3 tall: a full wall for the low-wall test | **0xC** | DOA2U's fall-over type (`IsFallOverWallType` 0x102480: 0x14 / 0x15 / 0x26) that gives WallSplatState 4 on the danger group. DOA3's own Danger Zone uses **0xC** for its sides (sDZ2_dat). 0xC gives state 4 in `ClassifyWallSplatOnWallHit` 0xA8EC0 and passes the slam test FUN_000AA440 (0xC / 0xD / 0x18). Not CUT: the walls are full height. |
  | 0x12 | 8 | the diagonal corners, 1.9 long | 10 (0xA) | a full splat wall, no danger; DOA3's Danger Zone's corners are 0xA too |
  | 0xFE | 12 | the outer bounds at ±16.02 | 0xFE | kept |

  For comparison, DOA3's Danger Zone (0x3D, loadfile.afs 966 / 969, sDZ2_dat 52,696 bytes) is a
  162 x 162 grid. Its sides are at ±10 (12 long, 0xC), its corners 5.66 long (0xA), its bounds
  0xFE. It is a different, bigger ring. The port uses DOA2U's geometry and DOA3's wall types.

## Effect inventory

Walked from Init / UpdateAndDraw / Lifecycle down to the shared engine.

* **Registered callbacks** (`SetExtraEffectFunc`):
  * 0 = `DangerZone_ApplyExtraEffect0` 0x17CD50;
  * 1 = `DangerZone_ApplyExtraEffect1` 0x182F20;
  * 3 = `DangerZone_ApplyExtraEffect3` 0x18A8A0;
  * 5 = `DangerZone_DrawExtraEffect5` 0x18D290.
* **Engine pieces used:**
  * glow: `StageSlot_InitFullResTarget`, `StageSlot_CreatePostFxShaders` /
    `StageSlot_ReleasePostFxShaders`, `SetStageGlowParams`, FUN_002768A0;
  * the stage SE system: 0x269290 init, 0x269870 per frame, 0x26A6E0, 0x26A770 (start record),
    0x26A800 (emitter position), `StopStageSE` 0x26A7B0;
  * wind: FUN_0026B130;
  * keyframe curves: 0x14AAC0 / 0x14AB10 / 0x14AB80 / 0x14ACF0 / 0x14BC40;
  * `TestSphereVisibility`, FUN_0014B4D0 (segment against sphere);
  * `ProcessCylinderOccluderFades`, FUN_0014A9C0;
  * `StartCameraShakeEvent`, rumble;
  * `Core::Math::Random`;
  * fighter lights (`ActiveLightDescs`, `ApplyActiveLight`, `CommitLights`), fog;
  * `SetXPRObjectRenderFlags`.

The port is a new **dangerzone.c** on the d2s core (as kokuan.c), with DOA2U's tables read from
DOA2.xbe at run time.

| # | Effect | DOA2U | Fight / cutscene | DOA3 / host mechanism | State |
|---|---|---|---|---|---|
| 1 | The clock: 330 at a fight start, 2094 otherwise. Wraps at 3754 back by 1660. Cycle counter 1..13. Frame counter. | `DangerZone_ResetClockAndPanels` 0x17FA30, `DangerZone_AdvanceClock` 0x17FC30; clock 0xE223D0, frame 0xE22688, cycle 0xE22600 | both | host state, advanced on live frames only (not in the pause); read back from the replay frame in playback (row 24) | done: clock_reset / clock_advance (live frames, not the pause); from dz_replay in the KO replay |
| 2 | The descent: ring matrix with tilt, shaft on curve 0, curve 1, floors passing at (0, ±50.72, ∓108.76), visibility flags | `DangerZone_InitMatrices` 0x17CD60, `DangerZone_BuildMatrices` 0x183090; motion paths 0x6F8798; matrices 0xE21E10 / 0xE21E50 / 0xE21E90; flags 0xE22460-0xE2249C | both | d2s stage matrices (as kokuan.c's), host visibility test | done: build_matrices, the visibility pairs s_vis |
| 3 | Motion curves: 91 keyframe curves from dat section 1, timed SEs, the secondary clock 0xE22610 (thresholds 140 ... 1551) | `DangerZone_ProcessMotionCurves` 0x189690 (0x189240, 0x1895B0), curve helpers 0x14AB10-0x14BC40, table 0xE21DF8 | both | port the curve helpers once into d2s.c (other stages use them) | done: d2s_fx curves (91 from section 1), lift_step / lift_seek / lift_sounds |
| 4 | Floors going past: one floor per 415 frames, sequence 0x6F6A10 {4..7} (count 0x6F6A14), draw functions 0x6F69F0[4..7] = 0x1858C0, 0x185A60, 0x18ADF0, 0x18AFB0 (0x18AFB0 is not a function in Ghidra yet) | `DangerZone_SeekFloorCurves` 0x189450, floor index 0xE22604 | both | dangerzone.c | done: floor_draw for kinds 4-7 (0x18AFB0 made a function: DangerZone_DrawFloorKind7), draw_floors |
| 5 | Animated parts A (4) | 0x18CC40 init; 0x1896E0, 0x18B2E0, 0x18B360 | both | dangerzone.c dz_parts, the dat's section 3 | done: parts_a0-a2 |
| 6 | Animated parts B (4 blocks) | 0x18CD70 init; 0x189860, 0x18B480, 0x18B650, 0x18B930, 0x18BCF0 | both | section 4 | done: parts_b0-b4 |
| 7 | Animated parts C | 0x18CA90 init; 0x1827E0, 0x189F50, 0x18A090, 0x18A220 | both | section 5 | done: parts_c0-c3 |
| 8 | Animated parts D, one set per side | 0x18CDE0 init; 0x189C30, 0x18C130, 0x18C380, 0x18C540, 0x18C7C0 | both | sections 6-9 | done: parts_d0-d4 (with their SEs) |
| 9 | Scenery draw lists with the stage's lights (saved / restored around each) | `DangerZone_DrawScenerySet0` 0x18A8B0, `_DrawScenerySet1` 0x18AAB0, `_DrawShaftSet` 0x18ABC0, `_DrawRingSet` 0x18B1B0, `_DrawRingLights` 0x18B0B0, `DangerZone_DrawIntroObjectAndFloors` 0x17D530, extra effect 0 (ring matrix 0xE22740), FUN_002775B0(0x6F46F0) when 0xE22468 | both | DOA3's object draw via d2s; **rule 9**: blend / alpha test / z write per material to be checked on each list | done: draw_set0 / set1 / shaft / floors / ring / ring_lights, the light sets per list |
| 10 | **Panel trigger** (danger wall): WallSplatState 4 or GroundSlamType 2 -> the nearest side, its nearest panel (of 5, index 2 skipped); the explosion at (fighter x, 1.7, z) | `DangerZone_TriggerPanelExplosion` 0x17FD00; panels 0x6F7954 -> 0xE21C00 (20 x 0x18) | fight | trigger on DOA3's Player +0x40 == 4 / +0x62 == 2 as DOA3's own 0x10DF40 does; the host RNG for anything random | done: explosion_trigger on Player +0x40 == 4 / +0x62 == 2 |
| 11 | **Panel explosion**: timer 90, state 3, 150 frames of particle bursts (7 emitters), SE emitter 0x4F at the panel, record 0x3E | `DangerZone_ProcessPanelExplosions` 0x188D90; emit 0x180CA0, 0x1810E0, 0x1813A0, 0x181890, 0x180EA0, 0x181750, 0x181D00; update 0x1806E0 / 0x180F00 / 0x1811B0 / 0x1814E0; block 0xE2171C[slot] + 0x4A9C | fight | dangerzone.c dz_explode; **host RNG** (not `Core::Math::Random`, which is the fight's in DOA3 too) | done: explosions_step, explosion_frame, the 7 emitters (d2s_fx_rand), SE 0x3E at the panel |
| 12 | Explosion particle draw: blends 0x302 / 1 (additive) and 0x302 / 0x303 | `DangerZone_DrawExplosionParticles` 0x1891C0 (0x181B60, 0x182070, 0x1815D0, 0x1808D0, 0x180FC0, 0x1812A0, 0x180AB0) via extra effect 5 0x18D290 | fight | d2s late draw (as Koku An's snow), point sprites or quads; rule 9 blends as listed | done: explosion_draw (late), sparks as point sprites |
| 13 | Explosion darkening: scenery alpha 0xE22804, glow 0xE22430, per-side 0xE22694 go dark except the exploding side; fog blackout | 0xE22730 = 150 (0x188D90); 0x183E30; 0x184500 (fog 0x6F8914 / 0x6F8918) | fight | dangerzone.c; fog through d2s fog hook | done: darken_step, fog_step's blackout |
| 14 | Glow (full-resolution target, post-fx shaders) while 0xE22430 > 0 | `StageSlot_InitFullResTarget` (Init), `StageSlot_CreatePostFxShaders` (0x182F50), `SetStageGlowParams` / FUN_002768A0(0x18CBF0) in 0x18D290 | fight | d3d8_post_glow.c (Yozakura's glow path) | **left out: core gap** (draw-into-target glow; Status 11b) |
| 15 | Ring wobble and camera shake on a danger hit: a rotation about the hit side's ±6 edge; `StartCameraShakeEvent(0x6F88A8)` | `DangerZone_StartRingWobble` 0x17CE10, `DangerZone_ApplyRingWobble` 0x17CF20 | fight | the wobble in dz matrices; the shake: DOA3's own Danger Zone shake if it has one (open question) | done: the wobble (wobble_start / wobble_apply) and, since rollback.488, the shake (`d2s_fx_shake_start(0x6F88A8)` each matching frame, as DOA2U) (Status 11c) |
| 16 | Fog: lerp 0x6F40F8 -> 0x6F4118 over clock 820-1060 | `DangerZone_ProcessFog` 0x184500 | both | d2s fog hook | done: fog_step; through dz_fog once k_g is wired, applied to the stage's draws now |
| 17 | Fighter lights: the nearest 2 of 12 sources 0x6F3F88; light sets 0x6F31C8 / 0x6F35E8 / 0x6F3488 blended at clock 200-300 / 430-530, damping 0x17D080; light rows 0x6F3068 -> 0xE22930 at Init; save 0x182FF0; extra effect 1 (0x17D250) | `DangerZone_ProcessFighterLights` 0x183E30, `DangerZone_SaveLights` 0x182FF0 | both | GuestStage.fighter_lights proxy (as Koku An's) | done: fighter_lights_step, light_sets_step (dz_fighter_lights needs k_g wired) |
| 18 | Panel warning lights: per side, starts 460 / 485 / 510 / 535, period 150; additive panel lights | `DangerZone_ProcessWarningLights` 0x186A40, `DangerZone_DrawPanelLights` 0x1867D0 (extra effect 3), reset 0x1865B0 | both | dangerzone.c; additive blend | done: warn_reset / warn_step / draw_panel_lights_add |
| 19 | Flares | `DangerZone_DrawFlares` 0x187540 (4 entries 0x6F8524; skipped while `StageAnimFrozen`) | both | dangerzone.c | done: flares_step, cones; lens flare (suns 0x6F46F0) through d2s_fx_flare |
| 20 | **Transparencies / fades**: 24 occluder spheres from dat section 2 against the camera-fighter lines (step 0.1; 1.0 on a camera cut); 16 fade callbacks 0x6F41A8; 4 cylinder occluders 0x6F7E00 | `DangerZone_ProcessOccluderFades` 0x183B90 (entries 0x6F2EEC), `DangerZone_ApplyFadeCallbacks` 0x1847C0, `ProcessCylinderOccluderFades`(0x6F7E00, 4) | both | dangerzone.c dz_fades; rule 9 | done: fades_occ, fades_boxes, d2s_fx_cyl_fades |
| 21 | Wind by phase (hair / cloth): FUN_0026B130 with 0x7AD6D4, presets 0x6F8724 / 0x6F8758, 0xE23858; velocity 0xE22098 / 0xE2209C | `DangerZone_ProcessWind` 0x1822B0 | both | open: needs DOA3's wind input, if it has one | done: wind_step (the smoke's drift; d2s_fx_wind_set_block, the two modified presets approximated by their xbe blocks) |
| 22 | Intro: an object dropping from y +70, dust burst at frame 0x1B3 (flyby / cutscene 0x9B), 60 dust billboards; rumble 0x862 at 0x1BA / 0x1EB, camera shake type 2 at 0x1D2 / 0x204 | 0x17D530, `DangerZone_ProcessIntroDust` 0x18A410, `DangerZone_SpawnIntroDust` 0x182B30, `DangerZone_DrawDustBillboards` 0x1829F0, `DangerZone_ResetDustPool` 0x182970, `DangerZone_ProcessIntroRumble` 0x18A720 | flyby / cutscene (dust), fight start (rumble) | dangerzone.c; DOA3 rumble | **left out**: the dust is flyby / cutscene 0x9B only, the rumble belongs to DOA2U's intro (DOA3 runs its own) |
| 23 | Stage SEs: the ambience and the one-shots (28 records, 49 emitters), explicit stops 0x29-0x56, starts (1, 0x38) / (1, 0x3D), the explosion (1, 0x3E) with emitter 0x4F at the panel, timed SEs from the curves, training ambience 0x401A | `DangerZone_ProcessStageSE` 0x183830, 0x1895B0, 0x188D90; init 0x269290, per frame 0x269870 | both | d2s SE interpreter (as Yozakura's / Koku An's), **after the bank fix** (Risks) | done: stage_se, timed SEs; training ambience 0x401A not kept |
| 24 | Replay record / playback of the clock and panel state | 0x17FD00 (record), `DangerZone_PlaybackPanelExplosion` 0x180470 | replay | the core's host-side record (D2S_REPLAY_BYTES, by the record's address) | done: dz_replay / dz_draw (2026-12-22, "Replays (rule 10)") |
| 25 | Reverb rooms 36 / 110 | 0x6E3128 + 9 * 8 | both | g_stage_rooms row, rooms translated (guide 13.4) | shared core (k_g env 35) |
| 26 | Footsteps: surface 4 | 0x14A4C0 -> 0x1824C0 | fight | d2s surface hook; bank's footstep waves | done: dz_surface 4 |
| - | Survival panel blink (0xDF4AB8, 0x186370 / 0x1867D0, 0xC38D0), Survival items (stage 2), section 10 | | Survival | out of scope | off |
| - | Net sync | `DangerZone_ApplyNetPanelState` 0x188890 | online | not needed offline | off |

**Init order** (0x18D020), for dz_init:
1. work areas (0xE226A8);
2. render flags;
3. 0x17CD60;
4. 0x17FA30;
5. the glow target;
6. light rows;
7. fog;
8. boxes 0x17D310 (0x6F4160);
9. the curves;
10. 0x1824D0, 0x18CC40, 0x18CDE0, 0x18CA90, 0x18CD70;
11. FUN_0014A9C0(0x6F7E00, 4);
12. 0x188C60;
13. 0x1865B0;
14. 0x17F6D0, 0x184BE0, 0x17E760;
15. FUN_00269290;
16. 0x182970.

**UpdateAndDraw order** (0x18D310), for dz_draw:
1. re-init (Story cutscene 0x15, menu);
2. world * T(0, 1, 0);
3. 0x182FF0;
4. net / replay / live trigger;
5. 0x189690;
6. the floor seek;
7. replay +0x62;
8. the animated parts;
9. 0x17CE10;
10. 0x183090;
11. 0x1822B0;
12. 0x184500;
13. 0x183B90;
14. 0x1847C0;
15. cylinder fades;
16. 0x188D90;
17. particle updates;
18. 0x183E30;
19. 0x186A40;
20. 0x18B0B0, 0x187540;
21. the draw lists;
22. 0x18A410;
23. 0x1829F0;
24. 0x183830;
25. 0x17FC30;
26. 0x18A720;
27. the extra effects;
28. FUN_00269870.

## Interaction rules and danger zones (rule 7)

Every DOA2U place that tests stage 9 (the DOA2U gen survey, plus 0x105380 and 0x101C00):

| Rule | DOA2U | DOA3 | Port |
|---|---|---|---|
| Fall edges / move boundaries | `QueryStageBoundaryAndDangerWalls` 0x105380: **no Danger Zone case** | 0xAA8C0 | nothing |
| Secondary fall group | `CheckSecondaryFallOverStage` 0x101C00: **not in it** | 0xABB40 (0x37 / 0x40 / 0x43 / 0x4C) | `d2s_secondary` must answer no for Danger Zone |
| Fall over the wall | `IsStageFallOverWallAllowed` 0x101B80: **not in it**, so a state-4 hit never falls | `CheckStageFallOverByMode` 0xABB80 (Lorelei, DOATEC inside mode 0, Azuchi castle) | nothing: the new id stays out of 0xABB80 |
| **The danger-wall group** | `FUN_00101B10`: stages 2, **9**, 0xD, 0x14, 0x18, 0x1F, 0x21, 0x25, 0x29, 0x2A, 0x31, 0x33, 0x38, and 5 in SubStageID 1 | `CheckStageFallOverAllowed` 0xABAE0: 0x3B, **0x3D** (DOA3's Danger Zone), 0x3E, 0x41, 0x4D, 0x35 in mode 1 (Koku An's 0x57 by override) | approve the new id in 0xABAE0 (recomp_manual.c, as for 0x57) |
| State 4 from a side hit | `ClassifyWallSplatOnWallHit` 0x103E30: a fall-over type (0x14) gives WallSplatState 4 | 0xA8EC0: 0xC / 0xD / 0x18 give 4 when 0xABAE0 or 0xABB80 approves | the wall map 0x14 -> 0xC and the 0xABAE0 approval |
| State 4 kept | `ProcessWallSplatAndSlamEffects` 0x107B60 keeps state 4 on the 0x101B10 group | 0xA8B10 keeps it via 0xABAE0 | covered by the 0xABAE0 approval |
| **Slam next to a side** (GroundSlamType 2) | 0x107B60 keeps GroundSlamType 2 only on the group and only near a 0x14 / 0x15 / 0x26 wall (`FUN_00105030`, nearest wall) | 0xA8B10 keeps Player +0x62 == 2 for 0x3B / 0x3D / 0x3E / 0x41 / 0x4D. This is a switch on stage - 0x35 < 0x19, table 0xA8DAB, so **a new id >= 0x4E falls to the default and is cleared**. It also needs the nearest wall to be 0xC / 0xD / 0x18 (FUN_000AA440). | **hand edit in 0xA8B10's switch**: the new id takes 0x3D's case (a `d2s_danger_stage(id)` test before the switch) |
| **Extra damage** on a state-4 splat | `StartWallSplatReactions` 0x107550: the ordinary splat (row 0; row 5 for a side hit; row 7 low wall, not here), plus into 0xDF38C8[p], added by `ApplyDamageToFighters` 0x115A80. Thrown: 0xDF3DE0[p] * 0.1601 (0x6A8020) + 4.0 (0x6A8024). Hit: 10.0 (0x6A802C). | `StartWallSplatReactions` 0xA7990: off the fall group, the splat plus 0x9B2440 = AccumulatedThrowOrHoldDamage * table + const. The table is 0x2D3B60 indexed by the danger level 0x5A27FC (default **2**, set in 0x87770). Row 2 = 0.1601 / 4 / 10 / 10, the same as DOA2U's. | DOA3's own: no change; the stage only has to be in the group |
| Slam damage | `FUN_00107170`: GroundSlamType 2 -> damage * 0.1601 + 4; type 1 -> 0x6A8030 / 0x6A8034; type 4 -> 0x6A803C; floor 7 handling (none here) | `FUN_000A6980`: the same, with the 0x2D3B60 table by danger level | DOA3's own |
| The explosion itself | 0x17FD00 -> 0x188D90 (row 10-15 of the inventory) | DOA3's Danger Zone 0x10DF40 (same trigger, 20 panels) | dangerzone.c, DOA2U's visuals on DOA3's trigger state |
| Survival stage choice | 0xCE050, 0xC7B40, 0x131470 | DOA3's own Survival pool | user decision |
| Footstep surface | 0x14A4C0 case 9 | 0x99B30 override (`yoz_footstep`) | d2s surface hook |

**The comparison with DOA3's own Danger Zone.** DOA3's danger-wall code is DOA2U's carried over,
renumbered:
* DOA2U's group 0x101B10 became 0xABAE0;
* the 0x6A8000 constants became the row-2 entries of the danger-level table 0x2D3B60;
* the trigger 0x17FD00 became 0x10DF40, with the same 20 panels and the same tests on +0x40 / +0x62.

So the rule follows the brief: **use DOA3's mechanism**. Map the sides to DOA3's danger-wall
type 0xC and put the new id in DOA3's danger group (0xABAE0 and 0xA8B10's slam switch). DOA3
then classifies, keeps the state, splats and adds the damage itself. At DOA3's default danger
level (2) the damage equals DOA2U's exactly. DOA3's danger-level option then also scales the
imported stage, as it scales DOA3's own Danger Zone. Only the visuals and sounds (the explosion,
darkening, wobble, shake) are DOA2U's, driven from DOA3's Player +0x40 / +0x62.

Check after the edits that DOA3's Danger Zone's other per-stage tests (0xA7990's side-hit row,
0xA8B10's switch) do nothing extra for 0x3D that the new id would then need.

## Replays (rule 10)

**Until 2026-12-22 no imported stage had a replay record:** the core's save was hooked on DOA3
0x104090, Lorelei's own writer. Now the core saves after the stage's update on each live frame
(`d2s_replay_save`, 32 bytes a record), plays the record back after ReplayPlayFrame 0x99D00
(before the stage's draw), and raises the stage's reset at the replay's first played frame.

### DOA2U (DOA2.xbe, read 2026-12-22)

* **Record**, `DangerZone_TriggerPanelExplosion` 0x17FD00, at the frame's start (before 0x188D90
  and AdvanceClock), INTRO / FIGHT / KO only:
  * +0x44 the clock, +0x48 the frame, +0x4A the darkening timer 0xE22730, +0x5F the lit side
    0xE223D4, +0x4B.. the broken bits (panel +0x12);
  * +0x61 the splatted fighter (0 none, 1, 2) and +0x60 its panel (side * 5 + index), every
    frame of the splat;
  * +0x62 the cycle 0xE22600 (0x18D310).
* **Playback**, `DangerZone_PlaybackPanelExplosion` 0x180470, in place of the trigger:
  * the replay's first frame clears every panel's state +0x15;
  * unless going backwards (0x8A7ED4), +0x61 != 0 sets the panel's +0x15 = 1; a jump ahead
    (0x8A7BE1) or going backwards clears them all;
  * the clock is lerped to the next record (0x8A7C98, fraction 0x8A7BE8); frame, timer, lit side
    and broken bits from the record; 0xE220D4 keeps its live value.
* **The rest runs in the replay as in the fight:** the curves (0x189690) and parts A-D on
  GetStageTimeStep, skipped only while the play position holds still (`g_bReplayPlayHeld`
  0x8A7EFE); the cycle from the played record DAT_008A7EDC +0x62; the panel timers and particles
  count (0x188D90). The clock does not advance (0x17FC30); the darkening timer is not counted.
* **+0x87 at the replay's start** (ResetStageFrameFlags 0x14C280) is a re-sync, not the Init:
  0xE22730 = 0, `DangerZone_ResetPanelStatesAndExplosions` 0x188D50, the lift seek from the clock,
  parts A2 / B4 / C3 / D4, the light-set copy, the warning lights, the SE restart. The Init runs
  only from StageWorkReset 0x14C4A0 (and the Story cutscene path).
* After the replay DOA2U goes on from the last played record's clock.

### Port (dangerzone.c, 2026-12-22)

* **Record = the frame's start**, captured in dz_draw before the trigger (`rp_capture`), written
  after the update by `dz_replay(b, 0)` with what came into the frame. 32 bytes:

  | Byte | Content |
  |---|---|
  | 0 | the clock (f32) |
  | 4 | the darkening timer 0xE22730 (s16) |
  | 6 | the lit side 0xE223D4 |
  | 7 | the cycle |
  | 8 | the broken bits (20) |
  | 12 | the panel set off this frame (0xFF none) |
  | 13 | the explosion's frame (0xFF none) |
  | 14 | a sequence number (u16) |
  | 16 | the explosion's panel |
  | 17 | the wobble: 1 axis, 2 edge -6, 4 started this frame |
  | 18 / 20 | the wobble 0xE22664 / 0xE22920 (u16), after this frame's start |
  | 22 | the explosion's seed |
  | 24 | three exploding panels {index, timer} |
  | 30 | the side the darkening keeps (0xE220D4) |
  | 31 | 0xD2 (a record of this stage's) |

* **Playback.** `dz_replay(b, 1)` only keeps the record; dz_draw applies it where DOA2U plays
  its own, after the re-sync. By the record's sequence number:
  * **The next record:** the clock, cycle, darkening and wobble from it, then the stage's own
    update runs once. The panel set off comes from the record (fighter state is not read), and
    lift, parts, panels, particles and warning lights step as in the fight.
  * **The same record again** (the 0.5 speed start): the stage holds still, as DOA2U on
    0x8A7EFE. No one-shot effect fires twice.
  * **Any other record** (the first, a rewind): DOA2U's +0x87 re-sync to the record's clock. The
    panels' states and timers come from the record, and the explosion is rebuilt from its seed
    and frame (`explo_rebuild`).
  * An explosion that started before the replay window shows mid-way at the first frame.
  * Rewinding is safe: each step back re-syncs.
* **The explosion's random numbers:** each of its frames re-seeds `d2s_fx_rand` from the seed
  (from the panel and the frame) and the frame. The fight and the replay then make the same
  pieces. DOA2U draws Core::Math::Random unseeded. This is the host's stage RNG, not the
  fight's.
* **The darkening:** side 0xE220D4 is set and the timer counted in the replay too. The update
  runs from the frame's start, so it gives the recorded next values. DOA2U shows the record's
  start values.
* **The shake:** the ring wobble's camera shake plays on the records where the wobble started,
  forward steps only.
* **The replay's start** (the core's reset, `d2s_take_reset` in phase 3): a re-sync, no
  `stage_init`. The live state (clock, cycle, darkening, wobble, all 20 panels, the explosion's
  frame and seed) is kept.
* **The replay's end:** that state is put back before a round's reset can take it, the
  explosion is rebuilt, and everything else re-syncs to the clock (ambience restart included).
  The next round's Init (`s_round`) then starts from the fight's last clock, not the replay's.
* **Left out:**
  * DOA2U's clock lerp: the stage steps a record at a time, as its records are.
  * A fourth panel exploding at once: not in the record; after a re-sync it shows as broken.
  * The smoke's wind drift in a rebuild uses the current phase's.
  * A streak's last frame (alpha 0 by then) is not drawn: the moves were split from the draw
    for the rebuild.
* **Testing:** with Logging=1 and the test switch, `[dangerzone] replay: re-sync to the
  record / backwards / over, the fight's state back` lines.

## Risks and open questions

1. **The sound bank (blocker).** env_DS.wva has 28 waves and 613,012 bytes. `build_se_bank`
   (doa2u_stage.c) refuses more than 16 waves and anything over `SE_BANK_MAX` 0x36000, the
   size of DOA3's stage SE slot buffers 0x946320 / 0x97C320. The waves are ADPCM. The four
   ~41 KB waves (18-21) and waves 6 / 8 (56 KB, 62 KB) alone are over the limit.

   Options:
   * (a) host-side playback for the stage SEs from a host buffer (the dsound HLE plays from host
     memory anyway);
   * (b) relocate and enlarge the stage SE slot buffers;
   * (c) split the bank, loading only the waves the records use (all 28 seem to be used: records
     38-65).

   Also check DOA3's limit on SE ids 0x4000 + n and on emitters (49).
2. **Converter section count.** `out_src[8]` is too small for 10-11 sections (shared core).
3. **Wind.** DOA3 may have no wind input for hair / cloth. If it has none, the wind effect (21)
   cannot be 1:1; report it to the user.
4. **Camera shake.** DOA2U's `StartCameraShakeEvent` (params 0x6F88A8, intro type 2). DOA3's
   Stage Select scripts have no shake op (guide section 9). Whether DOA3's fight camera has a
   shake (and what DOA3's Danger Zone does on an explosion) was not determined.
5. **0x18AFB0** (floor 7's draw function) is not a defined function in Ghidra. Create it
   (POST /create_function) before porting.
6. **Not determined:**
   * the shared light / fog rows for id 9 (0x6C9BF8 + 9 * 0x140 and the fog table). The stage
     overrides both from its own tables (0x6F3068, 0x6F40F8), so they may not matter;
   * the materials' blend / alpha / z-write per draw list (rule 9). Read each list's objects
     when porting;
   * the contents of section 10 (Survival only);
   * what the variation bytes +0xE / +0xF of the select entry pick.
7. **Danger level.** DOA2U has no danger-level option (fixed row 2). Using DOA3's table means a
   player who sets DOA3's option off or high gets different damage than DOA2U's. That follows
   "prefer DOA3's mechanism", but confirm it with the user. The alternative is to force row 2 for
   the imported id.
8. **The ring's size** differs from DOA3's Danger Zone (±6 against ±10). Moves tuned on DOA3's
   ring (ring-outs do not exist here, so this is minor) may hit the sides sooner.

## Implementation plan

1. **Shared core:**
   * grow `StageDef.out_src` to 12;
   * fix the bank limits (option a or b above);
   * add `d2s_danger_stage(id)` and use it in the 0xABAE0 override (Koku An's area-0 approval
     becomes one case of it) and in a new hand edit before 0xA8B10's slam switch;
   * add a replay +0x50 helper;
   * port the curve helpers 0x14AB10 / 0x14AB80 / 0x14ACF0 / 0x14BC40 into d2s.c.
2. **k_stage entry:** DS1 files, area 0 = 0x140ED0 (block 0, section 0); walls {0x14 -> 0xC,
   0x12 -> 0xA}; floors {15 -> 8}; `out_src` = sections 0 (ground) and 1-9 as they are (10 only
   if Survival is ever wanted); surface 4; name "DANGER ZONE".
3. **d2s rows:** DOA3 id (coordinator), T: names, file row, select entry 16 sprites, flyby 449,
   singles + Tag lists (rule 8: Random and automatic picks too), reverb rooms 36 / 110
   translated.
4. **dangerzone.c, static first:** work areas, matrices, curves, the floors, the animated parts,
   the draw lists, fog, fighter lights. Compare with DOA2U at clock times 330, 820, 1060 and
   2094, and in the Stage Select reel (re-init until the flyby camera).
5. **Transparencies:** the occluder fades (section 2), fade callbacks, cylinder occluders. Check
   each list's blend states (rule 9).
6. **Danger walls:** the wall map and the group approvals. Test that a hit into a side gives
   Player +0x40 = 4, the splat and the extra damage, and that a slam next to a side keeps
   +0x62 = 2.
7. **The explosion:** the trigger on DOA3's state, panels, particles (host RNG), darkening, glow,
   wobble, camera shake, SEs.
8. **Sound:** the bank, the SE records 38-65 and emitters 40-88 through the d2s interpreter,
   the explicit starts / stops, the timed SEs, the intro rumble.
9. **Intro and warning lights:** dust, rumble, warning-light cycles, flares.
10. **Replays:** the +0x50 record and playback. Test a replay with an explosion, and one that
    starts mid-cycle.
11. **Wind**, if DOA3 can take it.

**Effort:** the largest stage code ported so far. It has 138 functions against Koku An's 82,
plus four shared-core changes (dat sections, sound bank, danger group, replay area). On the other
hand it has no areas, no transitions, no props, no fall edges and no reflections. Expect about
1.5 times Koku An's stage-code work and less than Koku An's fall work. The bank fix is the one
piece that may need host audio work.

## Shared-function notes for the coordinator

These notes are not written to Ghidra plates (shared functions):

* **DOA2U `FUN_00101B10`**: the danger-wall stage group (2, 9, 0xD, 0x14, 0x18, 0x1F, 0x21, 0x25,
  0x29, 0x2A, 0x31, 0x33, 0x38; 5 in SubStageID 1). Used by `ProcessWallSplatAndSlamEffects`
  0x107B60 (state 4 and GroundSlamType 2 kept) and `StartWallSplatReactions` 0x107550. Its DOA3
  counterpart is `CheckStageFallOverAllowed` 0xABAE0. Every other imported stage whose DOA2U id
  is in this group (Koku An is not: its approval comes from 0x101B80) will need the same
  approval, so `d2s_danger_stage()` should be a table by DOA2U id, not a Danger Zone special
  case.
* **DOA3 0xABAE0** `CheckStageFallOverAllowed`: add the imported danger-group ids (Danger Zone in
  every area).
* **DOA3 0xA8B10** `ProcessWallSplatAndSlamEffects`: the +0x62 == 2 keep is a jump-table switch on
  stage - 0x35 (< 0x19, table 0xA8DAB). Ids >= 0x4E always fall to the default and lose slam 2.
  Imported danger stages need a hand edit there, as for 0xAA8C0.
* **DOA3 0xA7990 / 0xA6980**: the extra damage uses the danger-level table 0x2D3B60[0x5A27FC]
  (default level 2, set in 0x87770), row 2 = DOA2U's 0x6A8020-0x6A802C. No change needed.
* **DOA3 0xA8EC0** `ClassifyWallSplatOnWallHit`: 0xC / 0xD / 0x18 give state 4 when 0xABAE0 or
  0xABB80 approves. For danger stages map DOA2U's fall-over sides to 0xC (DOA3's Danger Zone's
  type). Use 0x18 only where DOA3's fall over the wall is wanted (Koku An).
* **DOA2U 0x1824C0** (named `StageProps_Count4`) is also Danger Zone's surface function
  (`GetStageSurfaceType` 0x14A4C0 case 9 returns its 4). The name is misleading.
* **DOA2U 0x269290** (the stage SE init) reads dat +0x28 (the section-10 offset) in Survival
  (0xC38D0). Any imported stage used for Survival would need that section.
* **The 0x48000 "limit"** (guide 5) is the start of a DOA3 stage's work area inside the 0x88000
  dat slot (0x8AA00, `[1][slot*3+1]`). The preload's 0x48000 (0x840D0 -> 0x5B1DD0) is a copy size
  that is unused for dats (destination 0x5B1DCC = 0). An imported stage's dat may use the whole
  0x88000. The guide's checklist line "fits 0x48000" should read 0x88000. Great Wall's raw
  518,964 bytes also fits.
* **The replay frame's per-stage area +0x50** (record 0x5CD560, playback 0x5CD558, blend
  0x5CD23C / 0x5CD2EC, playback flag 0x596A37 == 3) is DOA3's mechanism for stage state in
  replays (DOA3's Danger Zone uses 0x50-0x6F). It is a candidate for every imported stage with
  clocked or triggered state.
* **Curve helpers** 0x14AAC0 / 0x14AB10 / 0x14AB80 / 0x14ACF0 / 0x14BC40 (DOA2U keyframe curves)
  are shared by other stages. Port them once into d2s.c.
* **Guide 3.3** lists Danger Zone under damage floors. It has none (floor values 0 and 15 only).

## Tag jump-in (rollback.492)

DOA2U's Tag jump-in row for this stage (`g_abTagJumpInRows` 0x6AD790, stage 0x09): radius
5.8, 20 points at 0x6AD270. In a Tag fight, the incoming fighter jumps in from the point nearest
DOA3's aim. The core copies the row into DOA3's table under the stage's DOA3 id
(`tag_jumpins`, d2s.c; STAGE_IMPORT_GUIDE.md 27.1). Before this the jump-in used DOA3's
wall fallback: 0.6 outside the nearest wall, at floor + 3.

## Offscreen buffers and bloom (2026-12-23)

The rule for every stage is STAGE_IMPORT_GUIDE.md section 29. On this stage:

* **Offscreen buffers** (Xbox size x Reflection resolution):
  * None ported.
* **Bloom**: DOA2U's {div 4, threshold 0, TFACTOR 0xE22430} over a scene drawn into the bloom's own full-size target (0x2768A0 with the callback 0x18CBF0). **Not ported yet**: the core has no draw-into-target bloom.
