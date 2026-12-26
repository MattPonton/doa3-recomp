# Downtown (DOA2 Ultimate) as a DOA3 stage: research notes and status

Follows [STAGE_IMPORT_GUIDE.md](STAGE_IMPORT_GUIDE.md), shaped like
[KOKUAN_PORT.md](KOKUAN_PORT.md). The stage code is ported (doa3/src/game/recomp/downtown.c,
rollback.487); the Status table says what is left and the hand-test checklist is section 9.

Every Downtown function and table named here is written to the Ghidra project "DOA2.xbe",
with plate comments. All functions use the `Downtown_` prefix. Shared engine functions
keep their own plates; notes about them are in the last section.

Downtown is an arena: one area, no tiers and no fall. The work is in its scenery:

* elevated trains;
* two animated vehicles with lights;
* breakable shop windows and floor panels (the panels change the ground height);
* wobbling fences;
* a large StageFx fade table, DOA2U's generic engine, which the port does not have yet.

## Status

The guide's steps first, then one row per effect from the inventory below.

| Step | State | Where |
|---|---|---|
| 0 Shared core: d2s stage table row (k_g) | done: boot, draw, surface, `event = dt_event`, `replay = dt_replay`, `height = dt_height` (downtown.h). `events_poll` (downtown.c's own copy of events_frame) is off once the core has called dt_event | d2s.c |
| 1 Files, T: names, DOA3 id, file row (guide 5, 6) | done (rollback.486): DOA3 id 0x53, select row 0x16 (singles and Tag), dmy.bin bank 36, dip switch Downtown2U; `dt_boot` returns 1 once DOA2.xbe's tables read | d2s.c, doa2u_stage.c |
| 2 Ground: main ground from dat **section 3**; carry sections 0, 1, 2, 4, 5 (converter) | done (rollback.486): 163 x 163, 19 walls; sections 0-5 kept in place | doa2u_stage.c |
| 3 Stage Select row, art, flyby (3 scripts); reverb; lights, fog | the core's (k_g row, its tables: lights 0x6CE0B8, fog 0x6C99F8, reverb 84 / 158) | d2s.c |
| 4 Sound bank: env_DT.wva is 443,236 bytes | unblocked: D2S_SE_BANK_MAX is 0xC0000 | d2s.c |
| 5 Stage code: the effect inventory below | done but E8 / E13's draws (effect objects, core) and E22's wall-side test | downtown.c |
| 6 Props | none (Downtown has none) | |
| 7 Areas, transitions | none (one area) | |
| 8 Danger zones: move boundary set 0x440CD8 | the core's (`d2s_move_bounds`) | d2s.c |
| 9 Online | off | |

| # | Effect | DOA2U code / data | When | Port | State |
|---|---|---|---|---|---|
| E1 | Per-frame stage, billboard and view matrices | `Downtown_BuildFrameMatrices` 0x18E4E0 | both | `frame_matrices` | done |
| E2 | Elevated trains: motion, 2 lanes | `Downtown_SetupTrains` 0x18E5E0, `Downtown_UpdateTrains` 0x18E7B0 | fight + reel | `trains_setup` / `trains_update`; the reel's first train at 160, the other at 10000 | done |
| E3 | Trains: draw (8 cars, headlights additive) | `Downtown_DrawTrains` 0x18E9D0 | fight + reel | `trains_draw`; headlights into the last list, additive | done |
| E4 | Train sounds | `Downtown_UpdateTrainSEs` 0x18D9A0, table 0x6F9370, callbacks 0x191750 .. 0x18EC50; thresholds from the 9 static initialisers 0x343070 + k * 0x70 (read from their code) | fight + reel | `train_ses_update`, `tse_call` (d2s_se_trigger / _move / _fade_stop) | done |
| E5 | Shop windows: state, break, replay bits | 0x191B70, 0x192010, 0x191890, 0x18ECD0; table 0x6F95F0 | fight | `window_*`; triggered from the event (wall type 0x1F / 0x20) | done |
| E6 | Shop windows: draw (whole / broken, 7 shards) | `Downtown_DrawShopWindows` 0x18ED40 | fight + reel | `windows_draw` from the StageFx list (fx_call); LH multiply ported as DOA2U's (rotation rows only) | done |
| E7 | Window debris (20 per break) | 0x18EED0, 0x18F1A0, 0x18DBC0, 0x18DB60 | fight | host particles, slot 0 (last list) | done |
| E8 | Window smoke (30 per break, near / far split) | 0x18F360, 0x18F560, 0x18DD00, 0x18DC90 | fight | simulated; draws with DOA2U's effect objects (0xEB31A0) from the core's efc0.xpr loader `d2s_efc_obj` (2026-12-20; built, not yet seen in a fight) | partly |
| E9 | Floor panels: state, break, replay bits, persistence across rounds | 0x192520, 0x192130, 0x1921A0, 0x18F740 | fight | `panel_*`; whole again when both win counts (Player +0x60) are 0. The break needs GroundSlamType 1 / 4: throws give 1 on DOA3 too, strikes' 4 comes from `d2s_slam_type` (DOA3's reactions lost DOA2U's AnimDef op 0x88; until 2026-12-20 only throws broke the floor) | done |
| E10 | Floor panels: ground height | `Downtown_PatchPanelHeight` 0x1466D0, `Downtown_BlendPanelSeams` 0x146BF0 (+ FUN_00146890) | fight | `dt_height`: the panel grounds' parameters from replaying 0x143590 / 0x143650, grids from LNK 4 / 5 | done; needs the k_g `height` (core) |
| E11 | Floor panels: draw | `Downtown_DrawFloorPanels` 0x18F7B0 | fight + reel | `panels_draw` | done |
| E12 | Panel debris (100 per break) | 0x18F8A0, 0x18FB10, 0x18DE00, 0x18DDB0 | fight | host particles; faded ones into the last list | done |
| E13 | Panel dust (80 per break, near / far split) | 0x18FDD0, 0x190000, 0x18DF80, 0x18FD30 | fight | simulated; draws nothing until the effect objects exist (as E8) | partly (core) |
| E14 | Fence panels: wobble on wall hits | 0x190220, 0x1902D0, 0x1904E0, 0x190780 | fight | `fence_*`, drawn from the StageFx lists | done |
| E15 | Two animated vehicles: tracks, timing, occluder cylinders | 0x190900, 0x1925D0, 0x190A20 | fight + reel | d2s_fx tracks; cylinders bound to entries 12 / 13 | done |
| E16 | Vehicles: draw under 4 spot lights | 0x192790, 0x191410 (0x6F9220) | fight + reel | `vehicles_draw` (d2s_apply_lights, then the frame's lights back) | done |
| E17 | Vehicle sounds | table 0x6F9670, `Downtown_StopVehicleSEs` 0x1908B0 | fight + reel | DOA2U stops 8 SE ids (0x6F91A8); here the 8 records' emitters | done |
| E18 | Headlight beams | 0x190B30 | fight + reel | slot 0, last list, additive | done |
| E19 | Vehicle lights, pulsing | 0x190CA0 | fight + reel | slot 1, last list, additive | done |
| E20 | Depth-sorted props around the dust cloud | 0x190F90, 0x18E120, 0x18E0E0 | fight + reel | `props_sort`, `dust_cloud_draw` (slots 1 / 3) | done |
| E21 | StageFx fade table (12 PVX + 2 cylinders) | 0x6F8B28, points 0x6F8E38 | fight | d2s_fx_sfx_*; Init's entry stores replayed (0x192CDA) | done |
| E22 | Fade overrides | 0x191480, 0x1915A0 | fight | `fade_ignore` (DOA2U floor > 14; FindNearestWallForFighter's distance <= 0 not ported: no signed wall distance host side), `fade_force` (JUMPING, move 0x35) | done (approx.) |
| E23 | Opaque scenery list | list 0x6F89D0 | both | d2s_fx_sfx_list_plain | done |
| E24 | Additive scenery list | list 0x6F8A14 | both | d2s_fx_sfx_list_plain | done |
| E25 | Object 0x3B at locator group 9 | 0x18E190, 0x191150 | both | `at_group` | done |
| E26 | Blinking sign | 0x191040 | both | `sign_draw`, slot 1 | done |
| E27 | Lamp glows | 0x1911F0 (0x6F9214) | both | `glows_draw`, slot 1 | done |
| E28 | Per-group objects 0xD / 0xE | 0x191170, 0x1911B0 | both | `at_group_add` (additive, last list) | done |
| E29 | Random scenery variant | 0x191450 | both | `fx_call`; variant = rand & 1 at Init | done |
| E30 | Late passes (extra effect slots 0, 1, 3) | 0x1916C0, 0x1916F0, 0x18E570 | both | queued into DOA3's last render list at dt_draw's end, slot order kept (budget 420 objects) | done |
| E31 | Cutscene 0x72 animated object | 0x18E5C0, 0x18E070 | cutscene only | not ported (DOA3 has no such cutscene) | n/a |
| E32 | Lights and fog | lights 0x6CE0B8; fog 0x6C99F8 | both | the core's tables | core |
| E33 | Ambience and stage SE scripts | env_DT.wva | both | the core's SE interpreter (bank limit raised) | core |
| E34 | Reverb | rooms 84 / 158 | fight | the core | core |
| E35 | Footsteps | `GetStageSurfaceType` 0x14A4C0 returns 0 | fight | `dt_surface` returns 0 | done |
| E36 | Online state sync | `Downtown_NetSync_0..3` | online | not needed (online off) | n/a |

Not ported, with reasons: E31 (cutscene only), E36 (online), Init's training-mode branch
(StopStageSE of 19 SE ids and FUN_0026A6E0 on the vehicle / train records: DOA3's training
mode runs the stage's SE scripts as a fight does), UpdateFloorPanels / UpdateShopWindows /
UpdateFences' intro reset of the particle pools and StopStageSE(1, 0x374..0x376) (DOA2U
StageWork +0x87; the pools reset with every StageWorkReset here; at the replay's start the
+0x87 branches are ported: `replay_reset`, section 6).

That is 33 effects to port (E31 and E36 not needed, E1 is support). There are **no
reflections**: no Downtown code reaches ComputeStageMirrorCamera 0x279D60. There are no
props.

## 1. Identity

| | |
|---|---|
| STAGE_ID | 0x37 (Downtown) |
| Files | `StageFileIDs` 739 / 740 -> GameFileList 0xC90001 / 0xCA0001 = datahdd.afs **201 / 202**: `stage_DT.xpr` 6,279,168 bytes, `sDT_dat.bin` 189,424 bytes (0x2E3F0, **under the 0x48000 limit**, guide 5) |
| Ambience | `env_DT.wva` = datahdd.afs 417, **443,236 bytes, 25 waves: twice SE_BANK_MAX 0x36000 (221,184)** |
| Callbacks | `StageDrawFuncTables[0x37]` -> `Downtown_StageFuncs` 0x6F89C0: `Downtown_Init` 0x192B90, `Downtown_UpdateAndDraw` 0x1929A0, `Downtown_Lifecycle` 0x18E3A0 |
| Code | 0x18D9A0-0x192EEF, about 75 functions, all named in Ghidra |
| Props | `Downtown_PropInterface` 0x6F91C8 = {0x4BFD0, `Downtown_GetPropCollider` 0x18E050 (always 0), 0x136DC0, 0x4BFD0}: none |
| Footsteps | `GetStageSurfaceType` 0x14A4C0: ReturnZero for Downtown (and Ray House), so surface 0 everywhere |
| Reverb | rooms 84 / 158 (0x6E3128 + 0x37 * 8) |
| Stage SE row | 0x7AD248 + 0x37 * 12 = {20, 26, 26} |
| Lights / fog | lights row 0x6CE0B8; fog 0x6C99F8, mode 3, a warm grey, near -60, far 200 |
| Areas | one: no SubStageID, no TransitionID; not linked to another stage id |

**Dat sections.** The section table has 8 slots, 7 of them used:

| Section | Offset | Size | Contents | Port |
|---|---|---|---|---|
| 0 | 0x20 | 9,808 | 26 locator groups (BuildStageObjectMatrices 0x2657C0) | carry |
| 1 | 0x2670 | 3,404 | 'PVX' occluder volumes for the fade table | carry |
| 2 | 0x33BC | 44,644 | vehicle animation tracks (30) | carry |
| 3 | 0xE220 | 53,544 | **main ground** {grid, wall vertices, wall definitions} | LNK 0 |
| 4 | 0x1B348 | 10,108 | unbroken-panel ground | carry |
| 5 | 0x1DAC4 | 59,192 | broken-panel ground | carry |
| 6 | 0x2C1FC | 8,692 | cutscene 0x72 animation | drop (cutscene only) |

Unlike Yozakura and Koku An, **the main ground is not in section 0**. The converter needs
a per-stage section map: see the implementation plan.

**Lifecycle.** On message 1, `Downtown_Lifecycle` runs BuildStageObjectMatrices and
allocates the stage scratch: 0x2000, 0x118, 800, 0x3C0, 0xE10, 0xB40, fences * 8, 0x2D0,
0x3C0, plus the section-6 animation size. Message 2 clears 0xE23E34[slot]. The host port
keeps its own buffers instead.

## 2. Stage Select

* **Row.** The select table 0x6E22A4 has **21 rows plus Random** (row 21, id 0xFF), not 14
  as the guide says (10.3). Its first bytes are spans {first row, count}:
  * span 0 = {0, 16};
  * span 1 = {16, 5};
  * span 2 = {0, 21}.

  SelectionCount is at 0x6E22AA, entries at 0xDF5F10. Downtown is **row 18** (0x6E2454):
  name sprite 0x5004D, preview 0x5001C. The name list (FUN_0009BE40, index 18 via
  0x9B9E0) reads "THE DOWNTOWN"; the converter drops "THE" (guide 10.3).
* **Category: both.** SetupSelectionIDArraySpan 0x1354A0 is called from 0x1357A0:
  * single fights (not Tag, not Team) use span 2, all 21 rows;
  * Tag and Team use span 1, rows 16-20: Danger Zone, Cyclotron, Downtown, Ray House,
    Aquarium.

  GetStageIDFromEntrySolo 0x135550 maps a row to a stage id. Downtown therefore belongs in
  DOA3's singles list and in its Tag list.
* **Automatic picks in DOA2U** (GetStageIDToLoad 0xC7C80):
  * random singles table 0x692BD0 (21 entries, includes 0x37);
  * `RandomTagStages` 0x692BC8 = {9, 0x37, 0x38, 0x33, 0x36, 0xFF}, used by Tag and Team
    and by the Tag arcade (0xC7410 / 0xC7770);
  * Story: StoryModeStageList 0x8A3A30, filled by 0xC6D40 from StoryModeDefs; the random
    fill pool 0x692BA4 includes 0x37;
  * Survival forces Danger Zone, so Downtown is not in it.

  On the DOA3 side, add Downtown to every singles pool and every Tag / Team pool (guide
  10.5, 10.6).
* **Flyby.** 0x63FC90 + 0x37 * 8 -> list 0x63FC7C, **3 scripts**: 0x56, 0x57, 0x58.
  * Each script has a standard shape: op 0, op 10, then four op-13 channel starts
    (look-at, position, field of view, roll). Each channel script is one interpolation
    (op 2 / 3) and a hold (op 8).
  * Timing: script 0x56 runs 900 / 1800 frames, 0x57 and 0x58 run 600. All three end
    with ops 19 / 18 / 19.
  * Op 18 becomes DOA3's no-op 7 (guide 10.4). d2s.c's `stage_select_flyby` copies up to
    4 scripts, so 3 fit.
* **How DOA2U draws Downtown in its menu scroll** (rule 8). `Stage_IsMenuBackdrop`
  0x264F70 is true:
  * on the title screen;
  * on the main menu when !0x2A8960;
  * in attract mode when 0x87D25A == 2.

  While it is true:
  * `Downtown_ResetStageState` 0x192900 runs when the main-menu backdrop is Downtown
    (0x878391 == 3) and the camera is not scripted: UpdateAndDraw sets 0xE23AF0, and the
    next frame resets. A reel therefore starts clean, with no breaks, debris or fence
    motion.
  * Trains: the first comes after 160 frames, then the gap is 10000 frames, so one train
    per reel (`Downtown_UpdateTrains`, `Downtown_SetupTrains`).
  * Vehicles: their countdowns become 1200 / 1300 (`Downtown_UpdateVehicles`,
    `Downtown_InitVehicleTracks`).
  * `Downtown_ResetFloorPanels` clears the broken bitset.
  * `Downtown_UpdateFadeIgnoreOutside` and `Downtown_ForceFadeOpaqueOnFreestep` do
    nothing.
  * **No fades.** The fade test 0x2648F0 only tests fighters whose
    `Fighters::Data[i].IsDisplayed` is set. With no fighters, every entry's target is
    opaque, and a camera cut snaps alpha to the target.
  * Everything else runs as in a fight: blinking sign, lamp glows, vehicle lights, ambience.

  0xE56ED0 is 1 during UpdateAndDraw. It selects DrawOpaqueObject against DrawObjectEx
  flags 0x400 / 0x700 in the list interpreters; it is not a menu switch.

## 3. Ground

* **Setup.** SetupFloorAndWalls 0x143B10, case 0x37 -> `Downtown_SetupFloorAndWalls`
  0x1434C0. Its ground block reads from **dat section 3** (CurrentStageDataPtr = dat +
  dat[+0xC]):
  * cell 0.25, height scale 1024, 163 x 163 cells;
  * ref y -0.188, x and z -20.25..20.25;
  * 19 walls.

  InitStageCollisionData 0x144F70 -> `Downtown_InitCollisionGrounds` 0x144EF0 sets up two
  more grounds first, then the main one:
  * `Downtown_SetupPanelGroundWhole` 0x143590: section 4, cell 0.05, 71 x 71, scale
    4096, ref -0.05, ±1.75. Copied to 0xE0D6BC; ref y kept at 0xE0D620.
  * `Downtown_SetupPanelGroundBroken` 0x143650: section 5, cell 0.02, 172 x 172, ±1.72.
    Copied to 0xE0D624; ref y kept at 0xE0D654.

  `doa2u_stage_ground`'s straight-line replay should work on 0x1434C0; check the stores.
* **Floor values (main ground).**
  * 0: 3,121 cells, the fight floor inside x, z -8..8;
  * 8: 835 cells, x -2.75..7.75, z -3.5..7.5, also inside the arena;
  * 15: 22,613 cells, outside the walls.

  DOA2U gives value 8 no behaviour here:
  * footsteps are surface 0 everywhere (0x14A4C0);
  * DOA2U slips only on 5 / 6 / 9;
  * there is no damage floor.

  **Mapping by behaviour:** 0 -> 0, 8 -> 0, 15 -> 8 (DOA3's outside bit). Value 8 must
  not stay 8: DOA3 treats any value >= 8 as outside and would splat fighters in the open
  middle of the arena, as Yozakura's paving did (guide 8.3). Keep DOA2U's values in
  `s_floor2u` for anything that still reads them (nothing on Downtown; footsteps are
  surface 0).
* **Walls.** A 16 x 16 square, about 6.9 tall:
  * 0x1F x11: west x = -8; south z = -8, with a notch x -0.76..0.79 at z -7.78; north
    z = 7.99 (the shop windows);
  * 0x12 x4: east x = 8.01;
  * 0xFE x4: the ±20 outer bound.

  DOA2U 0x12 and 0x1F are both splat walls. 0x1F (and 0x20) also fire the stage event in
  ProcessWallSplatAndSlamEffects 0x107B60 (windows, fences). **Map both to DOA3's plain
  splat wall** (0xA, guide 8.4). The window / fence trigger is the host's, keyed on DOA2U's
  0x1F wall (keep the DOA2U type per wall host-side, as `s_floor2u` does for floors).
* **Floor panels change the ground** (E10). SampleHeight 0x146E90, FUN_00146920 and
  0x146890 have Downtown branches into `Downtown_PatchPanelHeight` 0x1466D0:
  * Inside x, z in (-8, 8), the floor is a 5 x 5 grid of 3.2 cells. Map
    `Downtown_PanelMap` 0x6E2890 holds 25 signed bytes: 17 panels, -1 for none.
  * In a panel cell, the height comes from the whole-panel ground or the broken-panel
    ground, by bit i of 0xE23A74 (via Stage_GetSlotEntryAndFlag 0x18F870).
  * ReferenceY = the kept ref y + the panel's y (0xE23948[i], from locator group 0x12 +
    0x34), at local coordinates in the cell, centred (-1.6).
  * `Downtown_BlendPanelSeams` 0x146BF0 blends bilinearly within 0.2 of a cell edge
    (gate 0x6E2920 = 1).
  * The gate is Stage_IsSlotDowntownFlagged 0x18E280 (0xE23E34[slot] == 1, set in Init).
  * The whole panel is a flat 0.2-high slab (top 1.15, rim 0.95). The broken one is a
    jagged cave-in (1.01..1.16).
  * Only the height changes: GetFloorTypeAtXZ is not patched.

  For DOA3, hook DOA3's height sampling (0xDBE20 and its callers; confirm which ones the
  fighters' feet, the camera and shadows use). Read both panel grounds from LNK sections
  carried by the converter.

## 4. Effect inventory

The order follows `Downtown_UpdateAndDraw` 0x1929A0.

1. **Reset and net.** If 0xE23AF0 is set, run `Downtown_ResetStageState` (menu
   backdrop, above). Then the net state buffers (offline: none).
2. Push the work matrix; `Downtown_BuildFrameMatrices` (E1); SaveActiveLights 0xE23BE8.
3. **Updates**, in order:
   1. trains (E2): `Downtown_UpdateTrains`;
   2. train SEs (E4): `Downtown_UpdateTrainSEs`;
   3. shop windows (E5): `Downtown_UpdateShopWindows`;
   4. window debris (E7): `Downtown_UpdateWindowDebris`;
   5. window smoke (E8): `Downtown_UpdateWindowSmoke`;
   6. floor panels (E9): `Downtown_UpdateFloorPanels`;
   7. panel debris (E12): `Downtown_UpdatePanelDebris`;
   8. panel dust (E13): `Downtown_UpdatePanelDust`;
   9. fences (E14): `Downtown_UpdateFences`;
   10. vehicles (E15): `Downtown_UpdateVehicles`;
   11. depth-sorted props (E20): `Downtown_DrawDepthSortedProps`;
   12. fade input (E22): `Downtown_UpdateFadeIgnoreOutside`;
   13. **StageFx fade update 0x2677D0(0)** (E21);
   14. fade input (E22): `Downtown_ForceFadeOpaqueOnFreestep`.
4. **Opaque draws:** trains (E3), floor panels (E11), panel debris (E12), list 0x6F89D0
   (E23), object 0x3B at group 9 (E25), additive list 0x6F8A14 (E24), StageFx pass 1
   (opaque entries, 0x266E50(1)), vehicles under their spot lights (E16).
5. **Frame counter** 0xE23ADC advances by the stage frame step (±0.701 rounding), unless
   StageAnimFrozen.
6. **Late passes**, through SetExtraEffectFunc (E30):
   * slot 0: headlight beams (E18) and window debris (E7);
   * slot 1: vehicle lights (E19), the far halves of the dust cloud, panel dust and window
     smoke, the blinking sign (E26) and the lamp glows (E27);
   * slot 3: the near halves of panel dust, dust cloud and window smoke, then **StageFx
     pass 0** (the faded entries, alpha < 1);
   * slot 5: cutscene 0x72 only (E31).

   The near / far split is about the fighter (`Downtown_DrawWindowSmoke` and the others
   take 0 / 1). Port the slots as DOA3 late passes after the fighters, in the same order.

**Details per effect**

* **Trains (E2-E4).**
  * Two lanes, state at 0xE238E8 + i * 0x24.
  * Position runs -220..90 at 0.7 per frame. The gap between trains is random,
    800..2200 frames.
  * Direction (-41.101, 0, -10.326), normalised; yaw at 0xE238D0.
  * 8 cars of objects 0x45 / 0x46, 13 apart, offset (-7.4121, 8, -29.2845).
  * Headlights: object 0x11, additive.
  * The SE table 0x6F9370 has 2 lanes x 10 entries of 0x20. It holds per-car thresholds and
    the callbacks `Downtown_TrainSECb_0..7`, and triggers SE records 0x1B6-0x1C3 at a car
    position. GetStageSERecord 0x26A7E0 / TriggerStageSERecord 0x26A730, with 0x2668A0 /
    0x2668E0 to trigger and move.
* **Shop windows (E5-E8).**
  * 4 windows (`Downtown_ShopWindowTable` 0x6F95F4, stride 0x14: z 8.214, x -0.955 /
    1.385 / 3.718 / 6.057). Their flags are at 0x6F9600 + n * 0x14: guest-static, reset
    by `Downtown_ResetShopWindows`.
  * A break makes 7 shards along locator group 0xB, 2.5619 apart (objects 0x54-0x5A, from
    0x6F8EF0), 20 debris (objects 0x52 / 0x53) and 30 smoke puffs (effect objects
    0xEB31A0[0x6F8F0C]), and plays SE record 0x1B2.
  * The windows are drawn whole or broken from the u16 pairs at 0x6F95F0, inside fade
    entry 2's list (callback).
* **Floor panels (E9-E13).**
  * 17 panels; whole object 0x3C (+ extras 0x6F8F20), broken 0x3D.
  * A break sets the bit, records the breaker (0xE23D50), starts a timer of 100, and
    spawns 100 debris (0x6F8F44 = 0x52 / 0x53, instanced) and 80 dust puffs (effect
    objects 0xEB31A0[0x6F8F48], 9 of them). It plays SE record 0x1B1; game SE 0x374 is
    stopped on reset.
  * **Breaks persist across rounds:** `Downtown_ResetFloorPanels` clears the bitset only
    in round 1 or the menu. Debris is reset each round.
* **Fences (E14).**
  * Locator groups 4 / 5 / 6, with 8 / 8 / 3 panels (`Downtown_FenceTable` 0x6F9640).
  * A wall hit within 1.0 of a panel starts a 25-frame wobble with SE record 0x1B5;
    0x376 is stopped on reset.
  * Frame objects 0x13-0x25 come from 0x6F8F90 / 0x6F8FC0 / 0x6F8FF0 and 0x6F8F5C. They
    are drawn inside fade entries 0-2's lists.
* **Vehicles (E15-E19).**
  * Two vehicles (`Downtown_VehicleTable` 0x6F9160, 2 x 0x24) on DOA2U animation tracks
    from dat section 2. The pointer table is 0x6F9080, over 30 tracks.
  * Track functions: load 0x264BC0, evaluate to a matrix 0x265C10 or a position
    0x265DA0, advance 0x265BC0, set frame 0x265BF0, reset 0x264B90.
  * After vehicle 1 passes frame 371, they restart 500..900 / 600..1000 frames later.
  * Each carries a fade cylinder (0xE23DC0, r 2.5, h 3.3) for fade entries 12 / 13
    (0x800C / 0x800D).
  * Sounds: table `Downtown_VehicleSETable` 0x6F9670 (8 entries, records 0x1C4-0x1CB at
    frames -100..186). `Downtown_StopVehicleSEs` stops 0x393-0x39A (0x6F91A8).
  * Drawn under the 4 lights of `Downtown_VehicleSpotLights` 0x6F9220, then the saved
    lights are restored.
  * Headlight beams: object 0x68 at group 0xD.
  * Lights: object 0x28 at group 0xC; pulsing 0x29 / 0x2A at group 0xE.
* **StageFx (E21-E24).**
  * Init calls 0x2647B0(section 1, 0x6F8B28, 14 entries, 0x6F8E38, 10 segment points, 0).
  * Fade entries 0-0xB are PVX occluders; 0x800C / 0x800D are the vehicle cylinders.
  * Each entry's draw list (ops 0-5 draw, 6 / 7 callbacks, 8 entry callback, 9 end) holds:
    * entries 0-2: fences;
    * entry 2: also the shop windows;
    * the other entries: scenery objects and 0xD / 0xE instances at their groups;
    * entry 7: also the random variant;
    * entry 10: also 0x3B at group 0xA;
    * entries 8 and 9: stubs.
  * Fades move ±0.1 per frame and snap on a camera cut. Sorting is by segment distance or
    by the camera distance.
  * The fade overrides (E22):
    * a fighter on floor > 0xE inside a wall is ignored by entries 0-3;
    * a jumping fighter in FREESTEP_BEGIN_DOWN | FORWARD forces entries 0-3 opaque.

    DOA3's move ids differ: map that move to DOA3's own free-step jump.
* **Small things (E25-E29).**
  * Object 0x3B at group 9 is instanced through 0x267590 / 0x2650F0.
  * Blinking sign: object 0x38 at group 0xF, 50-frame period.
  * Lamp glows: 0xF / 0x10 at groups 0x10 / 0x11 (0x6F9214), billboarded with 0xE23890.
  * The random variant 0xE23AEC is chosen at Init.

**Transparencies (rule 9).**
* Additive: train headlights, list 0x6F8A14 (object 0x12), headlight beams, vehicle
  lights, blinking sign, lamp glows.
* Alpha-blended: faded StageFx entries (pass 0, drawn late, after the fighters), smoke and
  dust (effect objects), window shards.
* The list interpreters switch between DrawOpaqueObject and DrawObjectEx 0x400 / 0x700 on
  0xE56ED0 and the entry's alpha.

Per-material blend, alpha-test and z-write states come from stage_DT.xpr (guide 11.3);
check the fences (likely alpha-tested) and the glass in a side-by-side comparison.

**Training modes.** Init stops SEs 0x374-0x380 and 0x393-0x39A, and resets record 0x1C4
and the train SEs.

## 5. Interaction rules and danger zones

A grep of DOA2U's code for compares with 0x37, each case checked in Ghidra:

| DOA2U rule | Where | DOA3 counterpart / plan |
|---|---|---|
| Move-dependent boundary: when GetBoundaryMoveRequirementMatch 0x10B960 >= 2, QueryBoundaryPolylines on **1 set** at 0x440CD8 (`Downtown_MoveBoundarySet`; points at 0x440CC0, 3 points along the north side, about z 7.2-9.1, x -4.1..8.4), wall type 0x11, NoMove | QueryStageBoundaryAndDangerWalls 0x105380, case 0x37 | DOA3's own rule 0xAA8C0, as Koku An: `move_bounds_src` case 0x37 -> {0x440CD8, 1} and the rollback.484 stage-switch hand edit. It is the shop awning: an airborne throw that carries a fighter up stops under it. |
| Fall edges / secondary fall | 0x105380, 0x101B10 / 0x101C70 / 0x101C00 / 0x101B80 | **none** for Downtown |
| Ground slam (GroundSlamType 1 or 4) -> stage event | ProcessWallSplatAndSlamEffects 0x107B60 -> FUN_0014A380 case 0x37 -> `Downtown_OnStageEvent` 0x1928C0 -> `Downtown_TryBreakFloorPanel` (panel box ±1.1165 around its centre) | host: on DOA3's ground slam (most likely Player +0x62 == 1, set by ProcessMotionSoundOpcodes 0x8F290; DOA3 0xA6980 uses it for damage-floor slams). Verify that it fires on the same moves (open question 1). |
| Wall splat or wall slam into wall type 0x1F / 0x20 (WallSplatState 1 with an impact pending, or GroundSlamType 2 with no prop) -> stage event | same chain -> `Downtown_TryBreakShopWindow` (0.75 from a window) and `Downtown_TryWobbleFence` (1.0 from a fence panel) | host: on DOA3's splat start (Player +0x40 turning 1, as Yozakura's thud) and its prop-slam path (+0x62 == 2, 0xA8B10), at the fighter's position against the DOA2U wall type kept host-side |
| Floor height over panels | SampleHeight 0x146E90 / 0x146920 / 0x146890 -> 0x1466D0 | host height hook (E10) |
| Damage floors / walls | none | none |
| Net sync | 0x14C1C0 / 0x14C1F0 / 0x14C220 / 0x14C250 -> 0x18E230 / 0x18E240 / 0x18E260 / 0x18E200 | not needed |

## 6. Replays (rule 10)

Status (2026-12-22): reworked. Until today the core's per-record save was hooked on DOA3
0x104090, Lorelei's own replay writer, so `dt_replay` never got a record; the core now saves
once a live frame after the stage's draw (`d2s_replay_save`) and plays after ReplayPlayFrame
0x99D00 (`d2s_replay_load`), and raises the stage's reset at the replay's first played
frame. Compile-checked only; not yet seen in game.

**DOA2U (DOA2.xbe, Ghidra).** One word in each record, ReplayDataPtr + 0x44, written in
INTRO / FIGHT / KO (the played record: DAT_008A7EDC + 0x44):

* bits 0-16: the 17 floor panels' broken bits; bits 17-18: the breaker (0xE23D50);
* bits 19-22: the 4 shop windows (0x6F9600 + 0x14 w);
* bits 23-24: the fence wobble's fighter (0xE238E8), 2 = none; named while
  `10 / speed + 0.5 - cooldown 0xE238E9 < 4` (the wobble's first 3 frames).

In REPLAY played forwards (`Stage_IsReplayPlayback` 0x18E360 is 0: 0x8A7ED4 clear),
`Downtown_UpdateFloorPanels` 0x1921A0 breaks a whole panel whose bit is set
(BreakFloorPanel 0x192130: fresh debris and dust, SE 0x1B1), `Downtown_UpdateShopWindows`
0x191B70 a window (BreakShopWindow 0x191890), `Downtown_UpdateFences` 0x1904E0 calls
TryWobbleFence 0x1902D0 for the named fighter once the cooldown is past 3. In either
direction a broken panel or window whose bit is clear is whole again. StageWork +0x87 (set
at the replay's start by ResetStageFrameFlags 0x14C280) or a backwards frame (0x8A7ED4)
clears the panels' debris and dust pools (0x18DDB0 / 0x18FD30) and resets the broken
windows' pieces (ResetShopWindows 0x18ECD0) with the windows kept broken, and stops SEs
0x374-0x376. Downtown's Init / ResetStageState 0x192900 do not run then: UpdateAndDraw
0x1929A0 resets only for the menu backdrop (0xE23AF0). The trains, vehicles and frame
counter are not in the record: DOA2U runs them on from the KO by the replay's time step
(g_flStageFrameStep, negative when rewinding). The replay's pieces are thrown with fresh
random values (Core::Math::Random), so they differ from the fight's.

**Port.** Each record gives its frame's state outright (rule 10 asks the fight's frame, also
for the trains, vehicles and pieces); nothing is detected again in the replay (`on_event`
returns in replays; the core's events are live-only). `dt_replay` layout (32 bytes):

| Bytes | What |
|---|---|
| 0-3 | u32: DOA2U's word (bits 0-24), 25-26 the trains' active bits, 27 the variant prop (Init's random pick, E29), 28-29 the last window break's window, 30 its smoke fighter, 31 = written |
| 4-7 | s16 x 2: the trains' positions (1/64) |
| 8-11 | u16 x 2: the vehicles' track frames (whole frames in a fight; the 5 tracks of a vehicle move together) |
| 12-13 | u16: the frame counter (the sign's and the vehicle lights' blink) |
| 14-19 | u16 x 3: wobbling fences, index &#124; timer << 6 &#124; frame << 11 (0xFFFF none) |
| 20-22 | the last panel break: u16 seed, u8 updates since (0 none, 255 long gone) |
| 23-25 | the last window break: u8 updates since, u16 seed |
| 26-31 | s16 x 3: the panel breaker's position at the break (1/256) |

* Downtown has its own random stream (Core::Math::Random's LCG, `irnd`; mixed from the
  shared stream at Init). A break draws a 16-bit seed, seeds the stream with it and throws
  its pieces from it (the panel's at the breaker's position, rounded to 1/256 in the fight
  too), so the replay throws exactly the fight's pieces.
* The record is written after the update, so a break's record already has its pieces one
  update on. A played record whose break is not the one shown (another seed or position,
  or fewer updates: rewinding) clears the pool, throws the pieces again from the seed and
  steps them on (step 1, as the fight) to the record's count. A break from before the
  replay's first frame shows its pieces where they lie; 255 = gone, nothing thrown. Each
  break overwrites its whole pool, so the last break alone gives the pool.
* The pieces, fences, trains, vehicles and counter move with the records, not with the
  draws (`s_anim` 0 in a replay with records): the slowed replay plays a record on two
  frames and the second changes nothing (`replay_apply` compares the bytes).
* The replay's start: the core's reset (`d2s_take_reset`) runs DOA2U's +0x87 branches
  (`replay_reset`: the pools), not Init, so the first record (it comes in before that draw)
  is kept, and the variant, trains and vehicles are not drawn again at random. The record is
  put in at the draw after the reset (`replay_apply`); the panel bits already in
  `dt_replay`, since DOA3's fighter code samples the floor (`dt_height`) before the draw.
* The replay's end: the fight's end state of the panels, breaker and windows (kept at the
  first played record) is put back (`replay_end`), so a skipped replay does not leave the
  next round's lasting panels short.
* Stage SEs stay off in the replay (the core). No records (an old fight in a highlight
  reel): the stage runs on as before.

Left out: DOA2U's jump to the newest record (0x8A7BE1 with 0x8A7C92; DOA3 has none); the
fences' cooldown and wobbling fighter (fight-only gates); fences beyond 3 wobbling at once
(3 kept); the trains' countdowns / gaps and the vehicles' countdowns (they only start the
next run, which the record gives); the train and vehicle SE triggered bits (SEs off).

## 7. Risks, open questions, plan, effort

**Open questions**
1. **Slam trigger.** Which DOA3 state stands for DOA2U's GroundSlamType 1 / 4? DOA2U sets
   it from motion-frame bits ((word +0x30 >> 11) & 7, 0xE7C00). DOA3's Player +0x62 is
   set in ProcessMotionSoundOpcodes 0x8F290 (1 at 0x8F47A, 2 at 0x8F76D; opcodes not
   identified) and from a table at 0x9A6E0. Confirm that +0x62 == 1 fires on the
   ground-slamming throws and hits that break panels in DOA2U.
2. **Panel height in DOA3.** Which DOA3 height samplers need the hook (feet, landing,
   camera, shadow, replay camera)? Does DOA3 cache heights per fighter?
3. **Effect objects 0xEB31A0** (smoke, dust; indices from 0x6F8F0C and 0x6F8F48). These
   are DOA2U's game-wide part objects (GetPartObject 0x4E4D0, InitializeBaseModelData
   0x2899C0), loaded from a common effect file, not stage_DT.xpr. The source file and
   whether d2s can load it are not determined.
4. **Stage SE row {20, 26, 26}.** The records and emitters themselves are not read yet
   (0x7AD248's row; record table as Yozakura's interpreter uses it). The SE records named
   above (0x1B1-0x1CB) go through GetStageSERecord, not the script interpreter.
5. **Floor value 8** (835 cells inside the arena): no DOA2U behaviour was found (not
   slippery, no footstep, no damage). It maps to 0, which is required (section 3). A
   visual check of what the region is (likely a paved patch) is still worth doing.
6. ProcessMotionSoundOpcodes's opcode numbers (6 / 0x16 likely) for +0x62.

**Risks**
* The **sound bank** is 2x SE_BANK_MAX: without a shared change, Downtown has no ambience,
  trains or vehicles.
* The **StageFx engine** is new to the port, and Downtown's scenery (14 fade entries
  holding most buildings) depends on it. Island, Dragon Hill, Crimson and Biolab use the
  same engine, so build it once.
* Panel heights affect the fight (rule 4's "anything that feeds the fight"). A wrong hook
  desyncs replays.
* The DOA2U anim-track evaluator (vehicles) is also new and shared.

**Implementation plan (ordered)**
1. **Shared: converter section map** (doa2u_stage.c): take the main ground from a
   per-stage section (Downtown 3). Carry the other sections, including 4 and 5 for the
   panel grounds; Downtown needs 0, 1, 2, 4 and 5. LNK keeps 7 sections (0 ground, 1-5
   as they are, 6 raised), so either map them into 1-5 by a per-stage table or extend
   LNK. Drop 6 (cutscene).
2. Shared: d2s stage-table row for 0x37:
   * id, files 201 / 202 and T: names;
   * its own dmy.bin entry (guide 13.1);
   * reverb 84 / 158, lights 0x6CE0B8, fog 0x6C99F8;
   * Stage Select row 18 art; flyby list 0x63FC7C (3 scripts);
   * `move_bounds_src` case 0x37 -> 0x440CD8, n = 1.
3. **Shared: sound bank over 0x36000.** Raise SE_BANK_MAX and the DOA3 stage bank
   buffers (0x2D3E80[4] / [5]) to at least 0x70000, or split env_DT across both stage
   slots. A smaller option is dropping waves, but all 25 appear to be used (trains,
   vehicles, breaks, ambience).
4. Ground: floor mapping (0, 8 -> 0; 15 -> 8), walls (0x12, 0x1F -> 0xA; all about 6.9
   tall, so no low-wall cut; check IsFullWallSplatType 0xAB240's default branch for the
   new id, guide 8.4), the DOA2U wall type kept per wall host-side.
5. Category: singles and Tag lists, random pools, automatic picks (guide 10.5, 10.6);
   check each pick path.
6. **Shared: d2s_fx.c**, a port of DOA2U's StageFx engine:
   * locator groups (0x2657C0, accessors 0x264AE0-0x264B70);
   * list interpreters 0x265490 / 0x2652F0;
   * fade table 0x2647B0 / 0x2677D0 / 0x266E50 with PVX occluders (0x14B4D0) and
     cylinders (0x14B690);
   * the instanced draw 0x267590 / 0x2650F0;
   * anim tracks 0x264BC0..0x265DA0;
   * stage-SE record helpers 0x266850 / 0x2668A0 / 0x2668E0 / 0x26A6E0 / 0x2650D0.

   Then Downtown's static scenery (E21, E23-E29).
7. downtown.c (new): trains (E2-E4), vehicles (E15-E19), late passes (E30), depth-sorted
   props (E20).
8. Breakables: floor panels with the height hook (E9-E13), windows (E5-E8), fences
   (E14), triggers from DOA3's slam and splat; replay rewind (section 6).
9. Menu reel: reset on entering the reel; reel rules for trains, vehicles and fades
   (section 2); screenshot comparison.
10. Move boundary hand test with a listed throw near the north awning.

**Effort.** About 2-3 weeks for one person, if the StageFx engine and anim tracks are
built here. About half of that (6-9 days) if d2s_fx.c is already done by another stage's
port. The bank change and the section map are about a day each. The panel height hook
and the replay rewind carry the most risk.

## 8. Shared-function notes for the coordinator

* **DOA2U StageFx engine** (shared with Island, Dragon Hill, Crimson, Biolab).
  * 0x2647B0: init(dat section, table, count, segment points, n segments, ?). Globals
    from 0xE57110; entries are 0x38 bytes:
    * +0: occluder id (high bit: a cylinder at +0x24);
    * +0x10: draw list;
    * +0x14 / +0x15: segment point indices;
    * +0x28: enable;
    * +0x30: alpha;
    * +0x34 / +0x35: per-fighter ignore.
  * 0x2677D0: per-frame update. Alpha moves ±0.1 and snaps on IsCameraCut or a camera
    change; sorting goes through 0x266F10 / 0x265720 / 0x266A10.
  * 0x2648F0: occluder tests, against **displayed fighters only** (so no fades in menus),
    PVX 0x14B4D0, cylinders ProcessCylinderOccluderFades 0x14B690.
  * 0x266E50(pass): pass 0 draws alpha < 1 entries, pass 1 the opaque ones, via 0x2652F0
    (ops 0-5 draw, 6 / 7 callbacks, 8 entry callback, 9 end). Downtown draws pass 0 from
    extra-effect slot 3 (after the fighters).
  * Unfaded list interpreter: 0x265490.
  * Instanced draw at a locator group: 0x267590 / 0x266990 / 0x2650F0.
  * BuildStageObjectMatrices 0x2657C0 builds into 0xE57068 + slot * 0x10. Accessors:
    0x264AE0 (record: matrix, translation at +0x30), 0x264B10 (rotation, degrees),
    0x264B40 (scale), 0x264B70 (count).
  * Anim tracks: 0x264BC0 / 0x265C10 / 0x265DA0 / 0x265BC0 / 0x265BF0 / 0x264B90.
  * Stage-SE records: 0x266850 (at a bone), 0x2668A0 (at a position), 0x2668E0 (move),
    0x26A6E0 (reset), 0x2650D0 (fade out), GetStageSERecord 0x26A7E0,
    TriggerStageSERecord 0x26A730, StopStageSE 0x26A7B0.
  * Stage_IsMenuBackdrop 0x264F70 (title; main menu with !0x2A8960; attract with
    0x87D25A == 2); Stage_IsReplayPlayback 0x18E360.
* **Guide 10.3 is wrong about "14 rows":** 0x6E22A4 holds 21 rows + Random, with three
  {first, count} spans at the start (0 = {0,16}, 1 = {16,5} for Tag / Team, 2 = {0,21} for
  singles); SetupSelectionIDArraySpan 0x1354A0 picks the span. AQUARIUM_PORT.md found
  the same.
* **The dat ground is not always section 0.** Downtown's main ground is section 3, and its
  panel grounds are sections 4 / 5. The converter needs a per-stage section map.
* **SampleHeight has stage branches** (0x146E90, 0x146920, 0x146890): Downtown's panels
  replace the ground locally. Other stages may do the same; read those branches.
* **SE_BANK_MAX 0x36000 is too small** for env_DT.wva (443,236 bytes). Other city stages
  may be large too.
* **0x105380 case 0x37**: one set at 0x440CD8, match >= 2, type 0x11. For
  `move_bounds_src`: `case 0x37: *va = 0x440CD8; *n = 1`.
* ProcessWallSplatAndSlamEffects 0x107B60 -> FUN_0014A380 is the per-stage "stage event"
  switch (slam types 1 / 4, splats into 0x1F / 0x20). Other stages with breakables use it.
  A shared d2s hook on DOA3's slam and splat would serve them all.
* GetStageSurfaceType 0x14A4C0 returns 0 for Downtown and Ray House.
* DOA2U `Fighters::Data[i].IsDisplayed` (stride 0x94, ends at 0x87AF78) gates the fade
  tests.

## 9. Hand-test checklist (rollback.487)

Build Release, `DOA3_SINGLE_WINDOW=0`, `Logging=1` (stderr in the log), dip switch
Downtown2U on, Versus, Downtown (DOA3 id 0x53). `DOA3_YOZAKURA_STORY` (test autopilot)
adds `[DOWNTOWN] init:` and `[DOWNTOWN] event` lines.

1. Boot: no `[DOWNTOWN] its tables could not be read` and no `panel grounds' setups could
   not be replayed` in the log; the stage is in the singles and Tag lists.
2. Scenery: buildings, shop fronts, lamps (glows face the camera), the blinking sign
   (50-frame cycle), object 0x3B instances, one of the two random variants (0x62 / 0x3E).
3. Fades: walk behind a building corner (12 PVX entries): it fades to its minimum and back
   (0.1 a frame, snaps on a camera cut). A vehicle between camera and fighter fades too.
4. Trains: within about 15-40 s a train crosses on the elevated rails (8 cars, headlights
   at the front); the second lane runs the other way. Sounds follow the cars (needs the
   bank). No train hangs at the ends (-220 / 90).
5. Vehicles: about 6 s after the round starts both vehicles drive their track; lights and
   headlight beams draw after the fighters; the second vehicle's lights pulse. Vehicle
   sounds start with them.
6. Floor panels: a ground slam (a throw that slams, Player +0x62 = 1 / 4) on a panel
   breaks it: broken mesh, 100 debris pieces bouncing and fading, SE 0x1B1. **With the
   k_g `height` wired**: fighters stand a little lower on a broken panel and the seams
   between panels are smooth; without it the height does not change.
7. Panels persist: break one in round 1, it stays broken in round 2; a new match starts
   whole.
8. Shop windows: splat or wall-slam a fighter into a shop window (north side, x about
   -1..6, z 8.2): glass breaks into 7 shards and 20 debris pieces, SE 0x1B2. Windows are
   whole again next round. (Smoke draws only once the effect objects exist.)
9. Fences: a wall hit against a fence panel makes it wobble for 25 frames, SE 0x1B5.
10. KO replay: panels and windows are whole until the replayed hit and break on it, the
    pieces flying as in the fight; a panel broken earlier (before the replay's start, or
    in an earlier round) is broken from the first frame with no new pieces; a fence
    wobbles at the replayed wall hit; the trains, vehicles and the sign's blink are where
    they were; rewinding (hold the button) undoes breaks and rebuilds the pieces; after
    the replay, the next round has the panels broken in the fight, also when the replay is
    skipped. Test log (d2s_test, DOA3_YOZAKURA_STORY=1): `[DOWNTOWN] replay record: panels ...`
    on each change, and the core's `the KO replay starts`.
11. Stage Select reel: the stage animates (first train after about 3 s), no fades.
12. Pause: everything holds; the budget: no missing fighter parts with many particles
    alive (panel debris + window debris at once).

## Tag jump-in (rollback.492)

DOA2U's Tag jump-in row for this stage (`g_abTagJumpInRows` 0x6AD790, stage 0x37): radius
7.0, 30 points at 0x6AD3B0. In a Tag fight, the incoming fighter jumps in from the point nearest
DOA3's aim. The core copies the row into DOA3's table under the stage's DOA3 id
(`tag_jumpins`, d2s.c; STAGE_IMPORT_GUIDE.md 27.1). Before this the jump-in used DOA3's
wall fallback: 0.6 outside the nearest wall, at floor + 3.

## Offscreen buffers and bloom (2026-12-23)

The rule for every stage is STAGE_IMPORT_GUIDE.md section 29. On this stage:

* **Offscreen buffers** (Xbox size x Reflection resolution):
  * None.
* **Bloom**: none in DOA2U.
