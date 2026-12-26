# Burai Zenin (DOA2 Ultimate) as a DOA3 stage: research notes and plan

Follows [STAGE_IMPORT_GUIDE.md](STAGE_IMPORT_GUIDE.md) and the shared machinery in
[STAGE_SELECTION_AND_REPLAY.md](STAGE_SELECTION_AND_REPLAY.md). The model is
[KOKUAN_PORT.md](KOKUAN_PORT.md). Every DOA2U function and table named here is also
written to the DOA2.xbe Ghidra project (prefix `BuraiZenin_`, plates end with
"doa3-recomp: buraizenin.c <function>" since 2026-12-08). The stage code is implemented in
`doa3/src/game/recomp/buraizenin.c` (see Status and "Implementation"); it is not hand-tested yet.

Burai Zenin is a rain-soaked night temple courtyard. It has one area, no props and no
fall edges. It needs no transition, so it is simpler than Koku An in that respect.
It has more effects than either earlier port. The effects are rain, puddle ripples and
splashes, lightning with thunder, cloud flashes, a glow, and many fades. Its sound bank
is 2.8 times DOA3's slot buffer, which blocks the port as the code stands.

## Status

| Step | State | Where (planned) |
|---|---|---|
| 0 Shared-core changes (sound bank size, SE interpreter limits, view-space emitters, move bounds case) | done by the coordinator's core pass (SE interpreter 64 records / 192 emitters with view-space emitters, `d2s_se_trigger(rec, NULL)` with the replay guard, `move_bounds_src` case 0x29) | doa2u_stage.c, d2s.c |
| 1 Files, T: names, DOA3 id (one of 0x4E-0x5D not taken), file row | done (rollback.486, shared-core pass): DOA3 id 0x50, select row 0x13 (singles), dmy.bin bank 33, dip switch BuraiZenin2U, skeleton buraizenin.c (bz_) with boot returning 0 (the stage stays off until it draws); STAGE_IMPORT_GUIDE.md 22 | d2s.c `k_g`, doa2u_stage.c `k_stage` |
| 2 Ground, walls, floor (converter) | done (rollback.486): k_stage row; host test 2026-12-08: 290 x 254, 162 walls (16 cut); dat 156,776; bank 657,120 (30 waves).  | doa2u_stage.c |
| 3 Stage Select row, art, flyby (DOA2U script 0x1C); reverb; lights, fog, fighter lights | lights / fog / fighter-light rows: the core reads them (d2s_tables); the lightning blend is buraizenin.c's (`lights_frame`, `bz_fighter_lights`: **needs the k_g row**, see "Core changes needed"); reverb: the row's rooms; Stage Select / flyby: the core's | d2s.c, buraizenin.c |
| 4 Interaction: the eave boundary through DOA3 0xAA8C0 | done in the core (`move_bounds_src` case 0x29: 0x440C50, 1 set); not hand-tested | d2s.c `move_bounds_src` |
| 5 Stage code: the effect inventory below | **implemented 2026-12-08** (buraizenin.c, `bz_boot` returns 1: the stage is on). Every fight / flyby row of the inventory is ported; the cutscene-only row 28 is left out. Slots 1 / 5 need `bz_late` in the k_g row to draw after the fighters; until then they draw from `bz_draw` (see "Core changes needed"). Compiles clean (standalone cl /W3); the full build was blocked by other files in progress; not run in game | buraizenin.c |
| 6 Sound: bank (env_TE.wva 30 waves + footsteps), 15 SE records, 127 emitters (125 view-space), thunder triggers | thunder triggers done (`bolts_update` -> `d2s_se_trigger(0xEF.., NULL)`); ResetStageSounds is the core's `se_reset` (it cuts every emitter and rewinds every record on StageWorkReset); the bank / records / emitters are the core's | doa2u_stage.c, d2s.c, buraizenin.c |
| 7 Replays | done 2026-12-22 (see Replays): the core's replay-start reset is taken as DOA2U's +0x87 only (the core's SE reset, no splash block that frame); no Init, the lightning / rain / ripples / splashes run on, as DOA2U; the splashes come again from the replayed bones. No `bz_replay` record (DOA2U keeps none for the stage); the k_g row needs no replay field | buraizenin.c |
| 8 Online | off | |

**rollback.491: the rain.** The rain lines did not show: the host's inline path drew
world-space LINELIST vertices as screen positions, so the drops became short dashes in
the top-left corner. The host now transforms them and draws each segment as a quad
`SET_LINE_WIDTH` wide (STAGE_IMPORT_GUIDE.md 26.3). `rain_draw` is unchanged.

## Implementation (buraizenin.c, 2026-12-08)

* **Tables.** `tables_load` (from `bz_boot`) reads every table named in the inventory
  from the player's DOA2.xbe: fades 0x78D820, scenery lists, bolt places, flash curve,
  flash lights 0x78E3D0 and fog 0x78E3B0, billboard and drip groups (through their
  pointer tables), cloud places, wind-anim frame lists, side buildings, emissive
  records, tex anims, splash bones / crown objects / crown frames, the stream layouts
  0x7AFF68. If one fails, the stage stays off.
* **Frame (`bz_draw`).** DOA2U's UpdateAndDraw order. Per-frame updates that DOA2U runs
  even while frozen (wind shift, fades) run once a frame. The ones gated by
  StageAnimFrozen run on `live`. The splash system runs in fights only (scene byte
  0x598E80 == 1); the emit not on a reset frame (DOA2U's flag +0x87), the whole block
  not on the replay's first frame (DOA2U's battle-state edge, StageWork +0x72).
* **Lists.**
  * Main-body draws use the frame's last list (`d2s_draw_alpha`) or draw now
    (`d2s_draw_opaque`).
  * Before the fighters' hair (2026-12-23, `d2s_draw_ex` 0x100): the sky, bolts, cloud
    flashes, emissive objects, texture animations, eave drips, billboards, droplets.
  * The late additive water, slot 1's wind-anim objects and slot 5's crowns and ripples go to this file's own list
    (1 MB, `xbox_HeapAllocHigh`). The screen flash goes to a second part of that list.
  * `bz_late` runs part 1 (stencil off), then the rain, then part 2 (ZEnable 0), then the
    glow.
  * Until `bz_late` has run in the last 2 frames, everything goes to the frame's list
    (room-checked), and the rain and glow are drawn in `bz_draw`. They are then before
    the fighters. This is the fallback while the core row lacks `late`.
* **Lighting.** The blended stage lights and fog are applied for the stage's draws and
  put back (the table's) at the end of `bz_draw`. `bz_fighter_lights` returns the
  fighters' rows blended the same way, as 22-dword descs.
* **Load detection.** `on_load` runs when the slot's xpr changes or object 0x60's radius
  is not the one it left. Its radius scale (x500) must run once a load.
* **Random numbers.** `d2s_fx_rand`, the shared Core::Math::Random, with DOA2U's call
  order in each function (Init's 256 droplet randoms included). The cutscene floaters'
  randoms are not drawn.
* **Left out.**
  * Cutscene-only code (row 28: scripted bolts, floaters, particles, cutscene glow and sky
    values). DOA3 has no DOA2U cutscenes.
  * Camera state 6 in FadeOccluders: DOA3 has no such camera.
  * The rain's stencil reference (0x40368 = 0): stencil is off around it.
  * `RestoreDefaultTextureStageStates`: `d2s_points_end` puts the states back.
  * Z writes during the rain: off (`d2s_points_begin`'s). DOA2U leaves them as they were.
  * The cutscene 0x10 special case in the proximity fades and wind-anim draw.

## Core changes needed (d2s.c, not this file)

1. **k_g row 0x13** (Burai Zenin):
   `{ 0x13, 33, -1, 0, { 0, 0 }, bz_boot, bz_draw, bz_surface, NULL, NULL, bz_fighter_lights, bz_late, D2S_LIST_SINGLES },`.
   This is the GuestStage `fighter_lights` and `late` fields. Both are declared in
   buraizenin.h.
   * Without `late`: the rain lines and glow draw before the fighters, and slots 1 / 5
     share the frame's list (about 760 objects).
   * Without `fighter_lights`: the lightning does not light the fighters.
2. Nothing else for the fighter lights. DOA3's LoadFighterLights (0xBC680) is called
   only from 0xBD5B0, which `d2s_draw_current` runs every frame before `bz_draw`. So
   `fighter_lights` is asked once a frame and follows the flash, one frame late (checked
   in Ghidra, 2026-12-08).
3. Optional (d2s_fx): `material_texture` (one material's first stage) belongs next to
   `d2s_fx_set_texture`.

## Hand-test checklist

Set `DOA3_SINGLE_WINDOW=0` and `Logging=1`, and enable the BuraiZenin2U dip switch. Pick
Burai Zenin (Stage Select row 0x13, singles). The log line `[BURAIZENIN] load: N wave
vertices; DOA3's droplet is/is not DOA2U's template` confirms the load. With
`DOA3_YOZAKURA_STORY`, a `[BURAIZENIN] frame:` line follows every 600 frames.

1. **Stage Select reel:** the courtyard, the rain falling, all four horizon pieces.
2. **Fight start:**
   * Rain lines in 4 widths, slanting with the wind.
   * Ripples on the stone paths and gravel.
   * Drips falling from the eaves, the water channels scrolling.
   * The side buildings' banners swinging when the wind blows (the wind-anim objects).
   * The lantern billboards glowing.
3. **Lightning (every 200-600 frames):**
   * A bolt in the sky, then its glow.
   * The scene flashes, and the sky dome hides during the flash.
   * The lit objects brighten, and the fog shifts to blue-grey.
   * Thunder 1 frame after the bolt (near or far), and a second far rumble 30-90 frames
     later.
   * Some 5-200 frames later, the cloud timer's soft flicker (no bolt).
4. **Cloud flashes:** faint additive puffs on the far clouds, chaining outward.
5. **Splashes:**
   * A fighter landing or falling on the wet ground throws droplets and a crown at the
     feet / hands.
   * A knock-down from height throws 24+ droplets.
   * The crowns are faint (alpha x 0.25).
6. **Fades:**
   * Walk the camera behind a pillar or wall: it fades out (0.1 a frame) and comes back.
   * Near the side buildings, the 4 proximity objects fade.
   * With the eye past x +-12.5, the side buildings fade.
7. **Footsteps:** stone paths (floor 6) give surface 0, the rest surface 5.
8. **Round 2:** the rain and lightning restart (Init), and the ambience keeps playing.
9. **KO replay:** see Replays, "Test". The rain and lightning carry on from the KO
   without a jump; splashes on the replayed motion.
10. **Pause:** rain, ripples, bolts and drips freeze.
11. **After the core row has `late` / `fighter_lights`:**
    * The rain is drawn over the fighters, and the glow is soft and over everything.
    * The fighters flash white-blue with the lightning.
    * The log line says `late on`.

## The DOA2U stage

| | |
|---|---|
| STAGE_ID | `STAGE_ID_BURAI_ZENIN` 0x29 (one area; not linked to any other id; no upper / lower tier) |
| Files | `StageFileIDs` 0x693C30[0x29] = 718 / 719 (0x2CF02CE) -> GameFileList 0xB40001 / 0xB50001 = datahdd.afs **180 / 181**: `stage_TE.xpr` **6,189,056** bytes, `sTE_dat.bin` **157,400** bytes (**under** the 0x48000 = 294,912 preload limit, guide 5) |
| Ambience | `env_TE.wva`, datahdd.afs **395** (file id 1369), **613,452** bytes, **30 waves**. Waves 12 and 13 are empty (offset 0). Waves 0-1 are stereo loops (the rain bed); the rest are mono (thunder, drips, gutters, wind) |
| Callbacks | `StageDrawFuncTables[0x29]` (0x6E2F78 + 0x29 * 0xC) -> `g_apBuraiZeninStageFuncs` 0x78D810: `BuraiZenin_Init` 0x254750, `BuraiZenin_UpdateAndDraw` 0x256DE0, `BuraiZenin_Lifecycle` 0x256810 |
| Code | 0x251B70-0x256FBF (62 functions), plus 5 Burai Zenin-only pieces of the shared splash system (0x27DBC0, 0x27DC70, 0x27DD90, 0x27DDD0, 0x27F700). `Unused29_UpdateAndDraw` 0x256FC0 follows; it is not ours |
| Props | none: 0x6E3360 + 0x29 * 4 = 0 (checked at the right base, rollback.486; the second system 0x6E3480 is 0 too) |
| Footsteps | `StageSurfaceSE_BuraiZenin` 0x2542A0 (through GetStageSurfaceType 0x14A4C0): floor 6 -> surface 0, else surface 5 |
| Reverb | rooms {70, 144} (0x6E3128 + 0x29 * 8). GetStageSlowMotionReverbRoom 0x14A140 has no Burai Zenin case, so slow motion uses the row's 144 |
| Stage SE row | 0x7AD248 + 0x29 * 12 = {enabled 12, record range 18, emitter range 18} -> records **0xE8-0xF6 (15)**, emitters **345-471 (127)** |
| BGM | FUN_000C89D0 gives track 0x2C (shared with the unused 0x2A). DOA3 picks its own (guide 13.5) |
| Lights / fog / fighter lights | read by d2s.c `tables_load` by id: 0x6C9BF8 + 0x29 * 0x140, 0x6C9318 + 0x29 * 0x20, 0x6CF4B8 / 0x6D4D78 + 0x29 * 0x140. Lightning blends both toward flash sets (below) |
| Work memory | Init carves its pools from the stage slot's buffers (`StageDataAddresses` 0x87D08C + slot * 0x14): rain drops from [2] (scratch, 2,750 x 0x3C = 165,000 bytes); ripples from dat + 0x30000 (128 x 0x14); drip groups from dat + 0x34000 (8 groups, 0x18 bytes each); the wind / rain velocity table from xpr + 0x5F8000 (0x140 x 16 bytes, which is **past the end of the 6.19 MB xpr file**). The port allocates its own pools (host side or `xbox_HeapAllocHigh` at boot) and never writes into DOA3's dat / xpr buffers |
| Cutscenes | 0x10, 0x13 and 0x36 are set on Burai Zenin (scripted bolts, the floaters, particles, glow values). They are left out (DOA3 has no DOA2U cutscenes) |

### Stage Select, flyby, category

* **DOA2U's select entry.** The entries start at `StageSelectionEntries` 0x6E22B0. The
  brief's "0x6E22A4 rows, +0xD id" is the same thing seen 0xC bytes early. Each entry is
  0x18 bytes: {random flag, id x3, u32 name sprite, u32 preview sprite, u32 third sprite,
  u16 map x / y, u32 flags}. Burai Zenin is **entry 3** (0x6E22F8):
  * ids 0x29 three times, so there are no variants;
  * name sprite **0x5003E**, preview **0x50013** (set 5, `spStgsel.xpr`), third sprite
    0x50029.
* **Category: singles only.** `SetupSelectionIDArraySpan` 0x1354A0 copies a span of
  entries from the {start, count} byte pairs at 0x6E22A4 into `StageEntriesIDs` 0xDF5F10,
  then appends Random (entry 0x15). The pairs are static (nothing else writes them):
  {0, 16}, {16, 5}, {0, 21}. FUN_001357A0 decides which span to use:
  * span 2 (entries 0-20, every stage) for single fights;
  * span 1 (entries 16-20: ids 0x09, 0x38, 0x37, 0x33, 0x36) when IsTagBattle 0x87D49D
    is set or the next mode is Team Battle. 0x1354A0 also forces span 1 in Tag.

  Burai Zenin (entry 3) is only in the singles span. The DOA3 port follows: singles list
  only, Random on singles, and the singles pools of the automatic picks
  (STAGE_SELECTION_AND_REPLAY.md 2-3).
* **Flyby.** 0x63FC90 + 0x29 * 8 -> list 0x63FC54, count 1. The list holds u16 script
  ids (IsStageSelectFlybyRunning 0x35D70 compares `nCamMode3AnimIdx` to them), and the
  one script is **0x1C**. Copy it as `stage_select_flyby` does for the others (guide 10.4).
* **How DOA2U draws the stage during its menu scroll.** The scroll runs the same
  UpdateAndDraw as a fight, so everything runs in it unless noted. These are the
  differences:
  * The sky dome's alpha 0xE478B0 is forced to 1 in the flyby and in cutscenes. In a fight
    it fades in by 0.015 a frame and drops to 0 under a lightning screen flash
    (`BuraiZenin_UpdateLightningState` 0x255D40).
  * All 4 sky / horizon objects 0x160-0x163 are drawn in the flyby and in cutscenes. In a
    fight, 2 of them are drawn, picked by the camera yaw 0x877EA4
    (`BuraiZenin_DrawScenery` 0x256A70).
  * Lightning runs in the scroll with the fight timer: a random bolt every 200-599 frames.
    Cutscenes use 20-139 frames, or fixed frames in 0x10 / 0x13 / 0x36. Thunder sounds
    follow the bolts (they are triggered by the bolt slots, not by the fight).
  * Rain, ripples, cloud flashes, UV scroll, vertex waves, wind objects, the texture
    animations and the glow all run.
  * The occluder fades (`BuraiZenin_FadeOccluders` 0x2563E0) run, but the per-fighter test
    is skipped for fighters that are not shown, so in the scroll **only the near-plane
    test** (0x14B5E0) can fade an occluder. This is the same as Koku An's
    (STAGE_SELECTION_AND_REPLAY.md 4.1). Camera state 6 forces all 13 opaque. That is not
    the flyby's state 3.
  * The proximity fades (`BuraiZenin_FadeNearFighterObjects` 0x2549B0) test the fighters'
    positions. With no fighters shown, nothing fades.
  * The side buildings' fade (`BuraiZenin_DrawSideBuildings` 0x2539F0) is camera-x driven,
    so it **does** fade in the scroll when the camera is beyond x +-12.5.
  * There are no splashes: the splash calls in UpdateAndDraw need battle state and no
    StageAnimFrozen, and there are no fighters.
* **DOA3 row.** Copy a template row as for Koku An. A third imported singles stage hits
  the 16-byte per-position variant array (STAGE_SELECTION_AND_REPLAY.md 1.2): Yozakura
  is position 14 and Koku An 15, so Burai Zenin would be 16. **That blocker must be fixed
  first.**

### Ground (one area)

`SetupFloorAndWalls` 0x143B10 case 0x29 -> **`SetupGround_BuraiZenin` 0x13F350**
(length 0xD6). It writes only `Ground::Data` 0xE0D690, so the block is 0:

* cell 0.175, scale 1024, ref y -0.001;
* x -25.375..25.375, z -20.3..24.15, **290 x 254** cells;
* 162 walls;
* it also sets 0xE0D64C = 0. It does not touch OtherData.

The dat has **2 top-level sections** (0x8, 0x24C40):

* **Section 0** is the ground table {grid 0x18, wall vertices 0x23F90, wall definitions
  0x24728, end 0x24C38}. So `in_sec` 0, `in_sub` 0.
* **Section 1** (0x24C40, 6,808 bytes) holds the occluder shapes. Its +0x14 table holds
  the records: +8 vertices, +0xC triangles, +0x10 bounding sphere (centre, radius at
  +0x1C). These are the same shapes Yozakura and Koku An use with
  `d2s_occluder_clear`. Keep section 1 as an input section in the LNK output (out_src
  {-1, 1}).

**Floor values**

The grid is 290 x 254 u16 (dump: scratch bzdat.txt):

| DOA2U value | Cells | Where | DOA2U behaviour | DOA3 |
|---|---|---|---|---|
| 6 | 7,203 | x -12.77..12.6, z -8.05..11.55: the stone paths (the central cross) and the front steps | footsteps surface 0; **slippery**: IsFighterOnSlipFloor 0x104AE0 slips a hit fighter on 5, 6 and 9 | **6** (DOA3's slip material, as Koku An's courtyard) |
| 9 | 6,223 | x -12.77..12.6, z -7.88..7.87: the wet gravel beds | footsteps surface 5; **slippery** (5 / 6 / 9) | **6** |
| 15 | 60,234 | outside | the usual outside | **8** |

Footsteps and body falls keep reading DOA2U's 6 / 9 through the stage's surface function
(as Koku An does). Ground heights inside are 1.0-1.08. There is no damage floor and no
fall edge.

**Walls**

162 definitions, 0x23F90 vertices (summary in bzdat.txt). The ring is x +-12.7, z -8.0..11.9:

| DOA2U type | Count | Where | DOA2U rule | DOA3 |
|---|---|---|---|---|
| 0x12 | 72 | the back line z -7.99 (x +-1.02..+-11.03), the front edge z 11.43-11.87 across the steps (x +-5.04), the side lines x +-12.0..12.7 and the short connectors at the side buildings' posts | full splat wall | **10** |
| 0x17 | 16 | the side buildings' fronts at x +-12.78, height 1.31-1.36 above the ground | low only under 1.2 (IsLowWallSplat 0x1062E0) | **CUT** (as Yozakura / Koku An). Every 0x17 here is above 1.2, so in practice all of them become 10 |
| 0x1A | 26 | the low edges: the garden beds' corners (z 4.5-7.9), the steps' diagonals (x +-5..7, z 7.9-11.4), the back corners (x +-11..12.7, z -8) and the back centre gap (x +-1.02 at z -7.96) | always low | **0x14** |
| 0xFE | 48 | the grid bound | bound | kept |

There are no fall-over walls (0x14 / 0x15 / 0x26), no pass-through walls (0x16) and no
no-splat walls (0x10).

For the converter, the `k_stage` row is:

* setup 0x13F350, len 0xD6, block 0;
* walls {0x12 -> 10, 0x17 -> CUT, 0x1A -> 0x14};
* floors {6 -> 6, 9 -> 6, 15 -> 8};
* out_n 2, out_src {-1, 1};
* surfaces {0, 5}.

The converted dat will be smaller than 157,400 bytes (the walls lose their y), so it fits.

## Effect inventory

Source: UpdateAndDraw 0x256DE0, Init 0x254750, Lifecycle 0x256810 and the extra-effect
slots 1 (`BuraiZenin_ExtraEffectSlot1` 0x256840) and 5 (`BuraiZenin_ExtraEffectSlot5`
0x256970).

UpdateAndDraw runs these in order:

1. it sets the object table (`StageXPROBJPointers` + slot) and the textures 0xEAAD20 + slot * 400;
2. it sets the rain count 0xE478BC = 2750 less the draw overload (GetStageDrawBudget 0x116840 - 0x1068);
3. `BuraiZenin_UpdateWind` 0x252CC0;
4. `BuraiZenin_FadeOccluders` 0x2563E0;
5. `BuraiZenin_ResetStageSounds` 0x2546B0;
6. `BuraiZenin_UpdateLightningState` 0x255D40;
7. `BuraiZenin_BlendLightningLightsFog` 0x252670;
8. `BuraiZenin_DrawScenery` 0x256A70;
9. `BuraiZenin_FadeNearFighterObjects` 0x2549B0;
10. `BuraiZenin_DrawSideBuildings` 0x2539F0;
11. `BuraiZenin_DrawEmissiveObjects` 0x255BA0;
12. the texture animations 0x256370 / 0x254330 / 0x254390;
13. when not frozen and in battle: the splash system (bone history 0x27D840(0 / 1), `BuraiZenin_EmitSplashes` 0x27F700, `BuraiZenin_AgeCrowns` 0x27DD90, `BuraiZenin_MoveDroplets` 0x27DDD0);
14. `BuraiZenin_ScrollWaterUVs` 0x252E80;
15. `BuraiZenin_UpdateVertexWaves` 0x255190;
16. cutscene 0x36's particles;
17. `BuraiZenin_DrawLateObjects` 0x2568E0.

Init registers SetExtraEffectFunc(1, 0x256840) and (5, 0x256970).

Each row below is "fight" unless marked otherwise. Material rules (rule 9) are noted where
DOA2U's code sets them. Everything else is the objects' own materials, which the
converter keeps.

| # | Effect | DOA2U functions / tables | Fight / cutscene | Proposed DOA3 / host mechanism | Status |
|---|---|---|---|---|---|
| 1 | Scenery draw: 10 objects drawn with ZFUNC state 0x40354 = 0x207 and stencil off; 0x47 entries of fade-group scenery; 16 opaque objects; the rotating sky dome (angle 0xE48BE8 += 0x10 a frame) at alpha 0xE478B0 | `BuraiZenin_DrawScenery` 0x256A70; `g_awBuraiZeninZAlwaysObjs` 0x78D8F0, `g_wBuraiZeninSceneryFadeList` 0x78D908, `g_awBuraiZeninOpaqueObjs` 0x78DAA0, `g_wBuraiZeninSkyObj` 0x78DA24 | fight + flyby | bz_draw: d2s_draw_opaque / d2s_draw_alpha in DOA2U's order; d2s_set_rs for 0x40354 (check which D3DRS 0x40354 is in DOA3's state numbering, rule 9); the sky with d2s_w_rot_y | done: `scenery_draw` (ZFUNC 0x40354 = 0x207 around the 10 objects, restored to 0x203; DOA3 state numbering is the NV2A method, as DOA2U's) |
| 2 | Sky / horizon picked by camera yaw: 2 of objects 0x160-0x163 (yaw 0x877EA4 thirds); all 4 in the flyby and cutscenes | inside 0x256A70 | fight + flyby | d2s_yaw; IsStageSelectFlybyRunning's equivalent (DOA3 camera mode 3 on the stage's script) | done: `scenery_draw` (flyby = DOA3 scene byte 0x598E80 != 1) |
| 3 | Occluder fades: 13 shapes from dat section 1, fade out when between the eye and a shown fighter or within the near plane, rate 0.1 (1 on a camera cut); a fighter on the outside floor (> 0xE) past a wall is left out; camera state 6: all opaque | `BuraiZenin_FadeOccluders` 0x2563E0, `g_dwBuraiZeninOccluderFades` 0x78D824 (13 x 0x10: alpha, min, flag, occluder index); 0x14B4D0, 0x14B5E0, 0x14B400 | fight + flyby (near plane only) | `d2s_occluder_clear` with a `use` mask, exactly as kokuan.c's fades (FindNearestWallForFighter -> DOA3's wall query) | done: `fades_update` (section 1, `d2s_occluder_clear`; the outside floor alone excludes a fighter; camera state 6 has no DOA3 camera) |
| 4 | Proximity fades: 4 objects fade by the camera's closeness to the fighters | `BuraiZenin_FadeNearFighterObjects` 0x2549B0, `g_awBuraiZeninProxFadeObjs` 0x78DA60 / 0x78DA70 | fight (cutscene 0x10 special case left out) | host port, d2s_bone_pos / fighter positions, d2s_eye | done: `prox_update` / `prox_draw` (DOA3 Player records' x / z) |
| 5 | Side buildings: 8 instances of object 0x1A4 (byte offset 0x690) + 5 objects, faded by the camera x beyond +-12.5 | `BuraiZenin_DrawSideBuildings` 0x2539F0, `g_flBuraiZeninSideInst` 0x78F78C, 0x78F944 | fight + flyby | host port (d2s_eye) | done: `side_update` / `side_draw` |
| 6 | Lightning bolts: 13 slots, random bolt every 200-599 frames (near / far, facing, direction 0-3), bolt life 45 / glow 75 frames, drawn as stage objects | `BuraiZenin_TickLightning` 0x253EB0, `BuraiZenin_StartRandomBolt` 0x2521D0, `BuraiZenin_ResetBolts` 0x252310, `BuraiZenin_UpdateBoltsAndThunder` 0x252340, `BuraiZenin_DrawBolts` 0x2524E0, `g_flBuraiZeninBoltPos` 0x78DB20 | fight + flyby (scripted bolts `BuraiZenin_StartScriptedBolt` 0x2520E0: cutscene only, left out) | host state machine, host RNG (visual only, rule 10: not in DOA3's replay record, see Replays) | done: `lightning_tick`, `bolt_start`, `bolts_update`, `bolts_draw` (`d2s_fx_rand`) |
| 7 | Thunder: when a bolt's delay ends, record 0xEF-0xF2 (near, by direction) or 0xF6-0xF3 (far); a second delay plays a random far one | inside 0x252340 -> GetStageSERecord + TriggerStageSERecord 0x26A730 | fight + flyby; DOA2U's trigger refuses while a replay jumps or rewinds (Replays) | `d2s_se_trigger(rec, NULL)`: needs a NULL position (the records select their own view-space emitters) and DOA2U's replay guard (shared notes) | done: `bolts_update` -> `d2s_se_trigger(rec, NULL)` |
| 8 | Lightning light and fog: the 4 active lights blended toward the flash set, the fog toward the flash fog, by the flash weights 0xE478A8 / 0xE478A4 (from the 90-frame flash counters 0xE47898..0xE4789E and curve 0x78DC48); also run in slot 1 so the fighters get it | `BuraiZenin_BlendLightningLightsFog` 0x252670, `g_flBuraiZeninFlashLights` 0x78E3D4 (4 x 0x14 dwords), `g_flBuraiZeninFlashFog` 0x78E3B8 (8 dwords) | fight + flyby | d2s_apply_lights (DOA2U layout, `full` 0) each frame from the blended set; k_g.fog = bz_fog returning the blended fog; read both flash sets from DOA2.xbe at boot | done: `lights_frame` / `lights_back` (stage lights and fog blended in `bz_draw`; not via k_g.fog) |
| 9 | Fighter lights under lightning | 0x252670 from slot 1 (after the fighters' lights are loaded) | fight | k_g.fighter_lights = bz_fighter_lights (blend DOA2U's fighter rows with the flash set) | implemented: `bz_fighter_lights`; **not wired** (k_g row). DOA3 loads the fighters' lights every frame (0xBD5B0 -> 0xBC680), so wiring it is enough |
| 10 | Screen flash: object 0x5E (0x178 / 4) scaled 75 x 48 in front of the camera, additive, alpha 0xE478B8 | `BuraiZenin_UpdateScreenFlash` 0x254210, `BuraiZenin_DrawScreenFlash` 0x256090 | fight + flyby | late list; d2s_set_blend(SRCALPHA, ONE) | done: `screen_flash_draw` (fx list part 2, run with ZEnable 0 by `bz_late`). **2026-12-12:** DOA2U's sizing (75 x 48 by sin(fov / 2), 0.301 before the eye, yaw / pitch only) is for its own 4:3 picture, FOV and near plane; under DOA3's camera it left parts of the screen bare (widening x alone was not enough). `d2s_screen_quad` (d2s.c) now builds the matrix from what DOA3 hands D3D: the view matrix's axes (roll included), a depth of twice the near plane (at least 0.301), and scales from the projection (depth / P11, depth / P22, x 1.25) over the object's own half extent. Miyama's sky flash uses it too |
| 11 | Cloud flashes: 5 groups x 4 billboards (object 0x5F = 0x17C / 4), cooldown 240-329, children 50-100 away, additive, camera-facing | `BuraiZenin_TickCloudFlashGroups` 0x253120, `BuraiZenin_SpawnCloudFlash` 0x253070, `BuraiZenin_UpdateCloudFlashes` 0x253230, `BuraiZenin_DrawCloudFlashes` 0x255940, `BuraiZenin_ResetCloudFlashes` 0x2531C0, `g_apBuraiZeninCloudFlashPos` 0x78F388 | fight + flyby | host port; billboards via the camera matrix (as Yozakura's petals) | done: `clouds_tick`, `cloud_spawn`, `clouds_update`, `clouds_draw` |
| 12 | Lightning-lit objects: 25 emissive objects brightened by the flash | `BuraiZenin_DrawEmissiveObjects` 0x255BA0, `g_awBuraiZeninEmissiveObjs` 0x78F95C | fight + flyby | d2s_draw_alpha with the flash weight | done: `emissive_draw` |
| 13 | Rain: 2,750 drops (spawn box x -17..13, y 10..12, z -11..11; 1 in 20 slow), wind drift by tier (table at xpr + 0x5F8000), drawn as LINELIST (DrawVerticesUP, FVF 0x42 = XYZ + DIFFUSE) in 4 groups with line width 0.3 / 0.6 / 0.9 / 1.2, edge antialias, render state 0x40304 = 1, alpha 0xE478AC * 50 (flash boost x1.5), fog colour 0x78DAC0 | `BuraiZenin_RespawnRainDrop` 0x251C40, `BuraiZenin_MoveRainDrops` 0x251E10, `BuraiZenin_DrawRain` 0x254DD0, StageFx_SetTimerByHeightTier 0x251B70 (shared, also 0x1D4750) | fight + flyby | host pool; **one batched line draw per group** (not 2,750 DrawVerticesUP calls). The host's D3D11 path supports wide lines (nv2a_pgraph_d3d11.c ~4836-4870). DOA3 has no rain effect to reuse. Draw count: DOA3 has no draw budget, so use the full 2,750 | done: `rain_respawn`, `rain_tier`, `rain_move`, `rain_draw` (DrawVerticesUP LINELIST in chunks of 512 lines, d2s_points_begin's states, the rain fog); 2,748 drawn as DOA2U (4 x 687) |
| 14 | Puddle ripples: 128 rings (x +-14, z +-11, ground + 0.05), 16-frame animation, camera-facing, scale 0.35 x 0.25, alpha 0.15, flags 0x700; only while the draw overload < 501 | `BuraiZenin_InitRipples` 0x251FB0, `BuraiZenin_RespawnRipple` 0x251F10, `BuraiZenin_UpdateRipples` 0x251FF0, `BuraiZenin_DrawRipples` 0x252040, `g_adwBuraiZeninRippleFrameObjs` 0x78DAE0 | fight + flyby | host pool + d2s_draw_alpha (always on: no budget) | done: `ripples_*` (always on: no draw budget) |
| 15 | Fighter splashes in the puddles: puddle level = ground + 0.3; a bone (6 bones of 0x7AF880) crossing it makes a crown; a drop from higher than 1.2 throws 24+ droplets; hands / feet an extra crown. Crowns are drawn at alpha x 0.25 on this stage | `BuraiZenin_EmitSplashes` 0x27F700, `BuraiZenin_SpawnCrown` 0x27DBC0, `BuraiZenin_SpawnDroplet` 0x27DC70, `BuraiZenin_AgeCrowns` 0x27DD90 (35 frames), `BuraiZenin_MoveDroplets` 0x27DDD0 (gravity 0.0027222, gone below y 0.9); shared: bone history 0x27D840 / 0x27D710, pools 0xE60E20 (16 crowns) / 0xE62228 (256 droplets, cap 0x80 here), crown draw 0x27E080 (slot 5), droplet draw 0x27E790 (slot 1), setup 0x27D7E0 / 0x27FD80 / 0x27FE10 (droplet vertex rescale 0.7 / 1.0), ground callback 0xE650A4 = LAB_0027DB90 (constant 1.2), floor test 0xE613F0 = ReturnTrue | fight only | host port of the 5 Burai Zenin pieces modelled on kokuan.c's spray_* (d2s_bone_pos, d2s_ground_height). Draw with **DOA3's own splash art**: DOA3 kept this system (0xE4BB0-0xE8290; 0xE6BF0 = DOA2U 0x27EA00; crown pool 0x9BB490, droplet list 0x9BECC0, common objects 0x599078 / 0x59907C, tables 0x299DE0 / 0x299E08). DOA3's draws 0xE5740 / 0xE66D0 switch on the stage id, so either draw from the host with those objects or add a gen case (shared notes) | done (host port of the 5 Burai Zenin pieces): `rings_update`, `ring_max`, `splash_emit`, `crown_spawn`, `drop_spawn`, `crowns_age`, `drops_move`, `crowns_draw`, `droplets_draw` on DOA3's bone lines 0x596AE0 and common objects 0x599078; the first droplet scaled 0.7 by the matrix (DOA3 keeps its vertices) |
| 16 | Water UV scroll: objects 0x3E-0x4C scroll +-0.015 a frame, the front or back set by camera yaw; drawn additively by the fade alpha; alpha-mask material on 0x3E / 0x3F | `BuraiZenin_ScrollWaterUVs` 0x252E80 (FUN_00286620), `BuraiZenin_DrawAdditiveWater` 0x255420, `BuraiZenin_SetAlphaMask` 0x2553C0 | fight + flyby | the UV offset as Yozakura's river (FUN_00286620's DOA3 counterpart); blend / alpha test per rule 9 | done: `water_scroll`, `late_objects_draw`, `alpha_mask` (on load) |
| 17 | Eave drips: 8 drip groups along the eaves, random phase | `BuraiZenin_InitDripGroups` 0x252E00, `BuraiZenin_DrawEaveDrips` 0x255840, `g_apBuraiZeninDripSrc` 0x78F090 (+ counts 0x78F0B0, 0x78F0D0, 0x78F0F0) | fight + flyby | host pool, d2s_draw_alpha | done: `drips_init`, `water_scroll` (the drips' step), `late_objects_draw` |
| 18 | Vertex wave on objects 0x18-0x1B (the hanging cloth / water surface) | `BuraiZenin_CopyWaveBaseVerts` 0x255060 (on load), `BuraiZenin_UpdateVertexWaves` 0x255190, `BuraiZenin_WaveObjectVerts` 0x2550C0 | fight + flyby | d2s_deform.c (as Yozakura's) | done: `wave_base` (on load), `wave_object`, `waves_update` (host loop on DOA3 streams {0, 2}; not d2s_deform.c) |
| 19 | Wind: the shared wind with the stage's table | `BuraiZenin_UpdateWind` 0x252CC0 -> FUN_0026BB80 | fight + flyby | as yozakura.c's wind port | done: `wind_update` (`d2s_fx_wind_reset(0x29)` at Init, `d2s_fx_wind_step` a live frame) |
| 20 | Wind-animated objects: 4 objects step through 4 states when the wind > 0.013; texture patch per state; alpha 0xE45DF0[i] | `BuraiZenin_InitWindAnimObjects` 0x253680, `BuraiZenin_UpdateWindAnimObjects` 0x2536E0, `BuraiZenin_SetAnimObjectTexture` 0x253870, `BuraiZenin_DrawWindAnimObjects` 0x2538C0, `g_apBuraiZeninWindAnimObjs` 0x78F720, positions 0x78F730 | fight + flyby (slot 1) | host port; texture swap by the material chain as DOA2U (or pick the object per state) | done: `wa_init`, `wa_update`, `wa_draw`, `material_texture` (local; TODO d2s_fx: move to shared) |
| 21 | Billboard groups: 6 groups (lantern glows) | `BuraiZenin_DrawBillboardGroups` 0x255200, `g_pBuraiZeninBillboardGroups` 0x78E368 (+ 0x78E380, 0x78E398, 0x78DE98) | fight + flyby (slot 1) | late list, camera-facing | done: `bb_draw` |
| 22 | Texture animations: 3 objects, 24-frame cycle, alpha 0.65 | `BuraiZenin_InitTexAnims` 0x2542D0, `BuraiZenin_TexAnimFrame` 0x256370, `BuraiZenin_StepTexAnims` 0x254330, `BuraiZenin_DrawTexAnims` 0x254390, `g_awBuraiZeninTexAnims` 0x78FAE8 | fight + flyby | host frame counter, d2s_draw_alpha | done: `texanim_init`, `texanim_frame` |
| 23 | Glow: SetStageGlowParams {3, 3, 0.1, 0xE478B4} + ApplyStageGlow, 0xE478B4 = 0.5 in fights (cutscene values differ); downsample target {5, 5, 0.1, 1.0} at Init; post-fx shaders on load / unload | slot 5 0x256970; StageSlot_InitDownsampleTarget, StageSlot_CreatePostFxShaders / ReleasePostFxShaders (Lifecycle) | fight + flyby | the host glow d3d8_post_glow.c, as Yozakura's glow | done: `d2s_fx_glow(0.1, 0.5, 3)` in `bz_late` (in `bz_draw` until the row has `late`) |
| 24 | Object render flags and draw distances on load (FUN_002863E0: object 0x60 500, 0x4D 20) | `BuraiZenin_OnLoad` 0x2566C0 | load | replicate the flags in bz_boot / first frame (rule 9: blend, alpha test, z write per material) | done: `on_load` (once a load: object 0x60's radius is the signature) |
| 25 | Ambience and stage SEs: 15 records 0xE8-0xF6, 127 emitters 345-471 (wave ids 0x4000-0x401D), opcodes 0, 1, 3, 4, 5, 6, 7, 9, 22 only. 0xE8-0xEE loop (the rain bed and random drips / gutters); 0xEF-0xF6 halt until the thunder trigger (row 7). On StageWorkReset: stop the 100 SE ids of 0x78FB40 and rewind 0xEF-0xF6 | `BuraiZenin_ResetStageSounds` 0x2546B0, `g_dwBuraiZeninStopSEs` 0x78FB40; scripts 0x79A658[0xE8..0xF6], emitters 0x79AED0 + i * 0x48; TickStageSoundScriptsAndEmitters 0x26AA10 | fight + flyby | d2s SE interpreter; **needs the shared changes** (bank size, 15 records, 127 emitters, view-space emitters: 125 of the 127 have +0x35 set) | done: thunder; ResetStageSounds = the core's `se_reset` |
| 26 | Footsteps / body falls | `StageSurfaceSE_BuraiZenin` 0x2542A0: 6 -> 0, else 5 | fight | bz_surface; doa2u_stage.c surfaces {0, 5} | done: `bz_surface` |
| 27 | Reverb | rooms 70 / 144 | fight | k_g area_rooms 0 (the row's), area_slow {0, 0} | done: the row's rooms (k_g area_rooms 0) |
| 28 | Cutscene-only: scripted bolts, 100 floaters (cutscene 0x13), particles (0x36), the cutscene glow / sky values | 0x2520E0, `BuraiZenin_InitCutsceneFloaters` 0x2534D0, `BuraiZenin_MoveCutsceneFloaters` 0x2535F0, `BuraiZenin_DrawCutsceneFloaters` 0x255A20, `BuraiZenin_CutsceneParticlesA/B/C` 0x2543F0 / 0x254490 / 0x2545C0 | cutscene only | left out | left out |
| 29 | Clear colour = fog colour (port choice, user request 2026-12-12; not DOA2U behaviour) | DOA3's main loop clears with 0xA48CE0 (0xA6477) and zeroes it (0xA6492) | fight + flyby | `clear_to_fog` after `lights_frame`: the live fog rgb (0xA49788..) as 0xFFRRGGBB, the next frame's clear; skipped when fog is off or the slot is already set this frame (a screen flash) | done |

There is **no floor reflection** (no mirror calls; rule: d2s_mirror.c is not needed), no
props and no breakables.

## Interaction rules and danger zones

These are the DOA2U rules that test 0x29. I took them from the 196 functions that read
the loaded stage id (scratch stage_readers.txt), searched for BURAI. A plain grep misses
jump tables.

| Rule | DOA2U | Effect on Burai Zenin | DOA3 counterpart | Plan |
|---|---|---|---|---|
| Move-dependent boundary | QueryStageBoundaryAndDangerWalls 0x105380, case 0x29: GetBoundaryMoveRequirementMatch, then QueryBoundaryPolylines(0x440C50, **1 set**), wall type 0x11. It does not depend on the match level or the area. No fall edges | The set at 0x440C50 is {0x440C40, 2 points}: the segment (5.4, 11.02)-(-5.4, 11.02), the main hall's eave line over the front steps. Inside (cross > 0 by 0x105080's sense) is z > 11.02 within x +-5.4. A move on DOA2U's list (air throws) stops at the eave | DOA3's own rule 0xAA8C0 (type 9, DOA3's airborne-throw lists 0x2D2F40 / 0x2D2F90) | `move_bounds_src`: `case 0x29: *va = 0x440C50; *n = 1;` (all areas). Test as Yozakura's: a forced fight on the steps |
| Fall over walls allowed | IsStageFallOverWallAllowed 0x101B80 includes 0x29 | Inert: it only matters for wall types 0x14 / 0x15 / 0x26 (IsFallOverWallType 0x102480), and Burai Zenin has none | none needed | nothing |
| Secondary fall-over group | CheckSecondaryFallOverStage 0x101C00 | 0x29 is **not** in it | — | `d2s_secondary` unchanged |
| Wall splat on a held / thrown fighter | StartWallSplatReactions 0x107550 has a 0x29 test | It sits inside the `SVar1 == STAGE_ID_DEMONS_CHURCH_UPPER` branch and then tests the loaded stage != 0x29, so it is dead code for Burai Zenin | — | nothing |
| Slip floor | IsFighterOnSlipFloor 0x104AE0 (5 / 6 / 9) | The whole ring (6 and 9) is slippery | DOA3 material 6 (0xA9AD0) | floors 6 / 9 -> 6 |
| Surface type | GetStageSurfaceType 0x14A4C0 -> StageSurfaceSE_BuraiZenin | footsteps | d2s_footstep | k_g.surface |
| Ground-material query | FUN_0014C0B0: for surface 6 it switches on the stage; 0x29 is in a group that only returns (no effect) | none | — | nothing |
| Splash system | 0x27E080 / 0x27E790 / 0x27FBF0 / 0x27FE10 switch on the stage | crown alpha x 0.25, the ground callback (1.2), the droplet cap 0x80 | DOA3 0xE5740 / 0xE66D0 | row 15 |
| BGM | 0xC89D0 | track 0x2C | DOA3's own | nothing |

**Danger zones: none.** There is no damage floor, no fall edge, no stage fall, no
transition and no hazard code. The only boundary is the eave line above.

## DOA3 mechanisms worth reusing (the nearest DOA3 stages)

DOA3 has no rain stage. Its Japanese stages are these:

* **Azuchi** (the room, 0x131780, and the outside, 0x137310). The outside has point-sprite
  embers (0x139450), which is the pattern `d2s_points_*` already wraps. These suit the
  cloud flashes and billboards if a sprite form is wanted.
* **Tao** (0x108930).

Azuchi's room and Tao are in DOA3's move-boundary rule **0xAA8C0**. Burai Zenin's eave
goes through the same rule.

Reuse these:

* DOA3's **splash system** (0xE4BB0-0xE8290, the same code as DOA2U's
  0x27C400-0x2801E0). Its users are Beach Day 0xEA7B0, Beach Evening 0xF0100, Ice Cave
  0x105210, Lost World 0x118FC0, DOATEC HK outside 0x11D4D0, Forest 0x178D23 and the snow
  0x15F7E5. Its pools, bone ids 0x299D84, callbacks 0x9BF5AC / 0x9BB900 and common
  objects 0x599078 / 0x59907C serve the puddle splashes.
* DOA3's **glow** through d3d8_post_glow.c, as Yozakura.
* **d2s_occluder_clear** for the 13 occluders, as Koku An.
* **d2s_apply_lights / k_g.fog / k_g.fighter_lights** for the lightning, as Koku An's
  light sets.

## Replays

DOA3 records per-frame state; it does not re-simulate (STAGE_SELECTION_AND_REPLAY.md 5).
Done 2026-12-22, from DOA2.xbe (Ghidra):

* **No stage state in DOA2U's records.** Nothing in Burai Zenin's code (0x251B70-0x256FBF)
  or its splash pieces (0x27D710, 0x27D840, 0x27DBC0-0x27DDD0, 0x27F700) reads the played
  record DAT_008A7EDC, Stage_IsReplayPlayback 0x18E360, Stage_IsLiveBattleNotReplay
  0x14F0A0, the seek flags 0x8A7BE1 / 0x8A7ED4 / 0x8A7C92 or the stage time step
  (g_flStageFrameStep 0x6E3094). RecordReplayFrame 0xE6C40 has no stage callback. So
  `bz_replay` is not written and the k_g row needs no replay field.
* **The replay's start.** ResetStageFrameFlags 0x14C280 sets StageWork +0x87 when the
  battle state turns to REPLAY. That flag is not StageWorkReset: StageUpdateTask 0x14C610
  calls StageWorkReset (and so BuraiZenin_Init) only on StageWork +0x86 (a load or slot
  change, RequestStageReinit 0x14A640 from the loader). For Burai Zenin +0x87 does only:
  * BuraiZenin_ResetStageSounds 0x2546B0: the 100 SEs of 0x78FB40 stopped, the thunder
    records 0xEF-0xF6 rewound (the core's SE reset, raised by `replay_start`);
  * no BuraiZenin_EmitSplashes that frame. The battle-state edge (StageWork +0x72 against
    CurrentBattleStateBak 0x878394) skips the whole splash block that frame (0x27D840 x 2,
    the emit, AgeCrowns, MoveDroplets); the water UVs and waves still run.
  `bz_draw` takes the core's `d2s_take_reset` during a replay (same xpr) as exactly that
  (`edge`): no `stage_init`. The lightning, flash, rain, ripples, drips, cloud flashes,
  crowns and droplets in the air run on, as DOA2U. (Until 2026-12-22 the file reset the
  lightning at the replay's start on the belief that DOA2U ran StageWorkReset there; it
  does not. With the core's new reset that would also have re-spawned the rain at y 10-12
  and emptied the ripples: a visible gap.)
* **Splashes** are made again from the replayed bones (DOA3's bone lines 0x596AE0), as
  DOA2U makes them from its replayed fighters: they build up from the replay's start.
  A repeated record (the 0.5 speed ramp) leaves the bones still, so no crossing and no
  splash fires twice. DOA2U ages crowns and moves droplets a frame a draw, not by the time
  step: the same here. Rewinding runs the emit on the reversed motion, as DOA2U (no
  backwards test in its emit). Nothing writes guest fighter state.
* **Ambient state** (lightning, rain, wind objects, texture animations) is random and
  not fight-driven: it runs on, as DOA2U's (Core::Math::Random).
* **Thunder in replays (correction).** DOA2U's TriggerStageSERecord 0x26A730 refuses only
  when the replay's play jumped ahead (g_bReplayPlayJumped 0x8A7BE1) or goes backwards
  (g_bReplayPlayBackwards 0x8A7ED4), in REPLAY or OVER with 0x875C10 == 4
  (ProcessReplayPlaybackFrame 0xE7780 sets them). A forward replay plays the thunder.
  The core's `d2s_se_trigger` refuses every stage SE in a replay: a core matter, reported.
* The ambience loops (records 0xE8-0xEE) keep running in a replay, as DOA2U.
* **Test.** A fight on Burai Zenin, with test logging on. Win a round by a knockdown in
  the puddles (a throw or a launcher, so a body hits the water). In the KO replay:
  * the log shows `the KO replay starts: DOA2U's +0x87 ...` once;
  * the rain keeps falling without a gap at the replay's start, the ripples go on;
  * a flash in progress at the KO fades out; bolts keep coming at random;
  * the splashes, crowns and droplets appear where the replayed fighters hit the water,
    once each, also through the slow start;
  * hold the rewind: no crash, splashes on the reversed motion;
  * the next round starts with the rain falling in from the top (Init, the port's round
    reset).

## Risks and open questions

1. **Sound bank (blocker).** The bank is env_TE.wva (613,452 bytes, 30 waves) plus the
   footstep and body-fall waves. That is about 0x98000 against DOA3's stage slot buffers
   of 0x36000 (0x946320 / 0x97C320), and `build_se_bank` also rejects `ec > 16`. DOA2U's
   own buffers are 0xBADFE0 / 0xC44020 (about 0x96040 each, SoundBanks 0x6A2528[5] / [6]).
   See the shared notes for the fix.
2. **SE interpreter limits.** `SE_RECS` is 8 (Burai Zenin needs 15), `SE_EMS` is 12 (127)
   and `SE_SCRIPT_DW` is 128 (the longest script, 0xF6, is 69 dwords, so it fits).
   `se_tables_load` refuses view-space emitters, and 125 of the 127 are view-space.
3. **Third imported singles stage**: the 16-byte variant array
   (STAGE_SELECTION_AND_REPLAY.md 1.2) must be fixed first.
4. **The xpr is 6.19 MB**, the largest imported so far (Koku An 5.34 MB). The converter
   re-lays the objects, so check that the converted xpr fits DOA3's xpr bank
   `[0][slot*3+0x20]` and the low heap's texture space under 64 MB (guide 6.x / 16.4).
   **Not determined.**
5. **Rain cost**: 2,750 line segments a frame. Batched, this is one draw per width group.
   Unbatched (DOA2U's way), it would be 2,750 draw calls. Check the host's wide-line path
   for antialiasing (DOA2U sets EdgeAntiAlias) and for the width-in-pixels scaling at
   higher internal resolutions (rule: match DOA2U's look at 1x).
6. **Render state 0x40354 = 0x207** (in 0x256A70) and 0x40304 = 1 (rain) are DOA2U
   D3D8-lib state encodings. Map them to DOA3's (the same XDK family; 0x207 looks like
   D3DCMP_ALWAYS). This needs a check against the d3d8 state table before use (rule 9).
7. Identify what the 25 emissive objects, the 6 billboard groups and the 4 wind-animated
   objects are on screen. The code is clear; the art labels are guesses (lanterns,
   chimes, banners). This needs a screenshot pass on DOA2U.
8. The cutscene ids 0x10 / 0x13 / 0x36 were not named. They are left out either way.
9. GetStageDrawBudget 0x116840 reduces the rain count and turns off ripples under load.
   The proposal is to always use the full effect. Confirm with the user.
10. Splash draws: DOA3's crown / droplet draws switch on the stage id. Decide between
    host drawing (no gen edit) and a gen case for the new id.

## Implementation plan (ordered)

1. **Shared core, sound**:
   * a bigger stage bank buffer for the imported stage's slot (repoint 0x2D3E7C / 0x2D3E80);
   * `build_se_bank` limits (ec up to 32, a per-stage SE_BANK_MAX);
   * SE interpreter: SE_RECS >= 15, SE_EMS >= 128, view-space emitters (+0x35: the
     position through the inverse view, as TickStageSoundScriptsAndEmitters 0x26AA10);
   * `d2s_se_trigger(rec, NULL)`, with DOA2U's replay guard.
2. **Shared core, Stage Select**: the variant array fix (STAGE_SELECTION_AND_REPLAY.md
   1.2), then the singles row and art (sprites 0x5003E / 0x50013), and flyby 0x1C.
3. **Ids and files**: the DOA3 id, a dmy.bin bank id of its own, the T: names
   `@2stgTE.xpr` / `@2sTE_dat.bin` / `@2envTE.wva`, and the `k_stage` / `k_g` rows
   (D2S_COUNT + 1).
4. **Ground**: the converter row (above). Check the converted dat and xpr sizes, the grid
   and the walls in the debug views, and the slip on 6 / 9.
5. **Move bounds**: `move_bounds_src` case 0x29, then a forced test on the steps (z > 11).
6. **buraizenin.c**, the basic draw: scenery order, sky, yaw sets, occluder / proximity /
   side fades, emissive objects, lights / fog / fighter lights, reverb, footsteps.
7. **Weather**: rain (batched lines), ripples, drips, UV scroll, vertex waves, wind and
   wind objects, texture animations, billboards.
8. **Lightning**: bolts, flash weights, light / fog blend, screen flash, cloud flashes,
   thunder triggers, glow.
9. **Splashes**: the emit / age / move port and the draw with DOA3's splash art.
10. **Flyby parity pass** against DOA2U screenshots (guide 10.4), then the replay checks
    (Replays, "Test").
11. The dip switch, random and automatic picks (singles pools), and the netplay table off.

**Effort.** Steps 1-2 are shared and the larger risk: 2-3 sessions, mostly sound. The
stage itself (steps 3-11) is about Koku An's size without the fall: 3-4 sessions. The
rain draw and the splash port are the two biggest single pieces.

## Shared-function notes for the coordinator

These are notes on shared functions whose Ghidra plates I did not touch.

* **QueryStageBoundaryAndDangerWalls 0x105380**, case 0x29:
  * move-dependent only (GetBoundaryMoveRequirementMatch), with no match-level
    split and no area split;
  * 1 set at 0x440C50 (points at 0x440C40: 2 points, (5.4, 11.02) -> (-5.4, 11.02)), wall
    type 0x11; no fall edges.
  * d2s.c `move_bounds_src`: `case 0x29: *va = 0x440C50u; *n = 1u; break;`.
* **SetupFloorAndWalls 0x143B10**, case 0x29 -> SetupGround_BuraiZenin 0x13F350 (renamed;
  Ground::Data only).
* **IsStageFallOverWallAllowed 0x101B80** lists 0x29, but it is inert (no 0x14 / 0x15 /
  0x26 walls on the stage).
* **CheckSecondaryFallOverStage 0x101C00** excludes 0x29: `d2s_secondary` needs no case.
* **StartWallSplatReactions 0x107550**: its 0x29 test is in dead code (inside the Demons Church upper branch).
* **FUN_0014C0B0** (a surface-6 stage switch): 0x29 returns with no effect.
* **IsFighterOnSlipFloor 0x104AE0**: 6 and 9 are both slip floors on this stage -> DOA3 6.
* **FUN_000C89D0** (BGM): 0x29 -> track 0x2C (0x2A too). DOA3 picks its own.
* **TriggerStageSERecord 0x26A730**: refuses in a replay only while its play jumped or
  goes backwards (0x8A7BE1 / 0x8A7ED4; corrected 2026-12-22). `d2s_se_trigger` should
  accept a NULL position (keep the record's own emitter).
  Burai Zenin's thunder needs both.
* **TickStageSoundScriptsAndEmitters 0x26AA10**: emitter +0x35 = view space (the position
  goes through the inverse of the view matrix, so the sound follows the camera). 125 of
  Burai Zenin's 127 emitters use it; the d2s interpreter rejects them today.
* **Stage sound banks.** `build_se_bank` needs these changes:
  * allow `ec` up to 32 (env_TE.wva has 30);
  * a bigger SE_BANK_MAX for this stage (about 0x98000).

  DOA3 reaches its two stage SE buffers 0x946320 / 0x97C320 only through the pointer
  table 0x2D3E7C / 0x2D3E80. The readers are FileIoRoutine 0x852F1, 0xA5870 (`mov eax,
  [ecx*4 + 0x2D3E7C]` before 0xA53F0) and the gen reads in recomp_0002 / recomp_0005.
  So the slot can be repointed to a bigger guest buffer (`xbox_HeapAllocHigh`) while the
  stage is loaded, with no code change to the readers. Verify that no reader assumes
  0x36000.
* **Splash system** (DOA2U 0x27C400-0x2801E0, DOA3 0xE4BB0-0xE8290):
  * DOA2U's 0x27E080 (crowns, a stage case with alpha x 0.25), 0x27E790, 0x27FBF0
    (ground callback LAB_0027DB90 for 0x29) and 0x27FE10 switch on the stage.
  * DOA3's draws 0xE5740 / 0xE66D0 switch on DOA3 ids, so a new id falls to their
    default.
  * The Burai Zenin-only pieces (0x27F700, 0x27DBC0, 0x27DC70, 0x27DD90, 0x27DDD0) are
    renamed `BuraiZenin_*`. The shared ones are not touched.
* **StageFx_SetTimerByHeightTier 0x251B70** sits in Burai Zenin's code range but is also
  called from 0x1D4750. I left it as is.
* **GetStageDrawBudget 0x116840**: Burai Zenin scales its rain by it (2,750 - (budget -
  0x1068)) and turns ripples off over 500.
* **DOA2U Stage Select spans** (`SetupSelectionIDArraySpan` 0x1354A0, the pairs at
  0x6E22A4, entries at 0x6E22B0):
  * singles use span 2 (entries 0-20);
  * Tag / Team use span 1 (entries 16-20: ids 0x09, 0x38, 0x37, 0x33, 0x36).

  This decides every DOA2U stage's category, so the other agents can use it.

## Offscreen buffers and bloom (2026-12-23)

The rule for every stage is STAGE_IMPORT_GUIDE.md section 29. On this stage:

* **Offscreen buffers** (Xbox size x Reflection resolution):
  * None besides the bloom's.
* **Bloom**: DOA2U's {div 3, threshold 0.1, TFACTOR 0.5 (0xE478B4 outside cutscenes)}, slot 5 (0x256970). Init's {5, 5, 0.1, 1.0} is replaced by it every frame. Ported.
