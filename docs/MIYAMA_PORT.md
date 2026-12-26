# Miyama (DOA2 Ultimate) as a DOA3 stage: research notes and port spec

Follows [STAGE_IMPORT_GUIDE.md](STAGE_IMPORT_GUIDE.md) and the shape of
[KOKUAN_PORT.md](KOKUAN_PORT.md). Dark is ported (doa3/src/game/recomp/miyama.c), fall's code too; spring and
winter are not. Every DOA2U function named here is also named, with a plate comment, in the DOA2.xbe Ghidra project.
Shared functions are left alone (see the last section).

Miyama is one ground in four "seasons": dark (a storm at night), spring, fall and winter.
DOA2U gives each season its own stage id, xpr, ambience bank and code. All four share
one dat, one ground and one set of walls.

## Status

Updated 2026-12-08 (the Miyama port pass). "Ported" = written and compiling, read
against DOA2.xbe; **not yet seen in a fight** (the shared build was broken by other
work in progress during the pass, so no in-game run was possible). The hand test is
the checklist at the end.

| Step | State | Where |
|---|---|---|
| 0 Decide: one DOA3 id with seasons as a host-side variant | done (coordinator: one id 0x55, four looks as host variants) | |
| 1 Files, T: names, DOA3 id, file row | done (rollback.486): id 0x55, select row 0x18 (singles and Tag), dmy.bin bank 38, dip switch Miyama2U; **dark's files only** (the per-season xpr / env need the core, "Core changes" below) | doa2u_stage.c, d2s.c |
| 2 Ground (one area), floor and wall conversion | done for dark / spring / fall (rollback.486). Winter's floor (all ground slippery, DOA3 6) needs the per-season floor map (core) | doa2u_stage.c |
| 3 Stage Select row, art, flyby; season choice | row, art, list done (core). Reel: the stage drawn with fades opaque (not updated outside fights), lightning running, rope still: as designed below. Season choice: core design below, not wired | d2s.c |
| 4 Sound: env bank, SE rows, footsteps, reverb | the slot buffers are 0xC0000 since rollback.486, so env_MI fits; the SE interpreter runs dark's row {6, 10, 10} (records 137-147); thunder = record 0x8C (140, in range) through `d2s_se_trigger`; footsteps surface 5 (`mi_surface`, by season). Not heard yet | d2s.c, miyama.c |
| 5 Dark effects (inventory below) | **ported**, every fight effect; the rain / particles / drift grid are cutscene-only (below). Needs four k_g fields wired (fog, late, event, replay) | miyama.c |
| 5 Fall effects | **ported**, every fight effect (the kicked leaves too) | miyama.c |
| 5 Spring effects | **ported**, every fight effect: scenery, chain objects (local engine, TODO d2s_fx), ground scatter, objects 0x26, additive 0x67 / 0x68, foot trail and petals. Cutscene 0x38 / 0x45 / 0x54 and Tengu parts left out | miyama.c |
| 5 Winter effects | **ported**, every fight effect: fog animation, swaying scenery (ZBias), objects 0x13, deformable snow (d2s_deform), snow spray (d2s_fx_spray), snowfall (point sprites in `mi_late`). The slip floor is the core's winter floor map (DOA3 6). Not done: the shadow lift (below). Cutscene 0x74 and Tengu parts left out | miyama.c |
| 6 Props | none | |
| 7 Transitions / tiers | none (one area) | |
| 8 Danger zones | none | |
| 9 Online | off | |
| boot | `mi_boot` returns 1 once DOA2.xbe's tables read: the stage is on behind the Miyama2U dip switch | miyama.c |

## The DOA2U stage

| | Dark | Spring | Fall | Winter |
|---|---|---|---|---|
| STAGE_ID | `STAGE_ID_MIYAMA_DARK` 0x12 | `STAGE_ID_MIYAMA_SPRING` 0x3F | `STAGE_ID_MIYAMA_FALL` 0x40 | `STAGE_ID_MIYAMA_WINTER` 0x41 |
| xpr (datahdd.afs) | 207 `stage_MI.xpr` 5,249,024 B | 211 `stage_MISM.xpr` 5,249,024 B | 209 `stage_MIAU.xpr` 4,974,592 B | 213 `stage_MIWI.xpr` 4,800,512 B |
| dat (datahdd.afs) | 208 `sMI_dat.bin` | 212 `sMISM_dat.bin` | 210 `sMIAU_dat.bin` | 214 `sMIWI_dat.bin` |
| Ambience | 404 `env_MI.wva` 504,164 B | 406 `env_MISM.wva` 442,660 B | 407 `env_MIAU.wva` 442,660 B | 408 `env_MIWI.wva` 434,020 B |
| Callbacks (0x6E2F78 + id * 4) | 0x742EF8: `MiyamaDark_Init` 0x1D7840, `_UpdateAndDraw` 0x1D7A90, `_Lifecycle` 0x1D72E0 | 0x745E3C: `MiyamaSpring_Init` 0x1DE370, 0x1DE4D0, 0x1DCD90 | 0x7443A0: `MiyamaFall_Init` 0x1D8BB0, 0x1D98B0, 0x1D8C80 | 0x746B98: `MiyamaWinter_Init` 0x1E2F80, 0x1E3210, 0x1E3060 |
| Footsteps (GetStageSurfaceType 0x14A4C0) | `StageProps_Count5`: surface 5 | `StageSurfaceSE_MiyamaSpring` 0x1D9C40: floor 8 -> 9, else 5 | 5 | `StageSurfaceSE_Always8` 0x1DE7B0: 8 (snow) |
| Reverb (0x6E3128 + id * 8) | rooms 46 / 120 | 92 / 166 | 93 / 167 | 94 / 168 |
| Stage SE row (0x7AD248 + id * 12) | {6, 10, 10} | {23, 29, 29} | {24, 30, 30} | {25, 31, 31} |
| Wind block (StageWorkReset -> 0x26B300 reads 0x7ADB80[id]) | 0x7ADA7C | 0x7ADA7C | 0x7ADA7C | 0x7AD604 |
| Lights / fog / fighter lights | the id's rows: 0x6C9BF8 + id * 0x140, 0x6C9318 + id * 0x20, 0x6CF4B8 + id * 0x140, 0x6D4D78 + id * 0x140 (guide 3.1) | same | same | same; also a light set at 0xE33AA8 written by the winter code |
| Flyby (0x63FC90 + id * 8) | list 0x63FC44, 1 script (0x30) | same list | same list | same list |
| Props | none | none | none | none |

The env bank's file id comes from `g_awStageEnvBankFileIds` 0x693D90 (u16 per stage id,
read by GetVoiceBankFileId 0xD46F0 mode 1): 0x12 -> 1378 (env_MI), 0x1B -> 1379
(env_MISP), 0x3F -> 1380 (MISM), 0x40 -> 1381 (MIAU), 0x41 -> 1382 (MIWI); file id - 0x3CE
= datahdd.afs entry. **env_MISP belongs to the unused stage 0x1B**, not to spring. MISP,
MISM and MIAU are byte-identical (15 waves, 0x4000-0x400E); MIWI has 14 waves; env_MI has
only waves 13-19 (0x400D-0x4013: the storm).

Stage 0x1B (`UnusedStage1B_Init` 0x1DE6E0, `_UpdateAndDraw` 0x1DE710, `_Lifecycle`
0x1DE770) is in every Miyama switch but is a stub with no files in use. Ignore it.

### The dat

All four dats are **byte-identical** (77,712 bytes, 0x12F90; md5 4dff9d07160c...). That is
far under DOA3's 0x48000 limit (guide 5). Two sections:

* section 0 (offset 0x8): the ground `{grid 0x20, wall vertices 0x104FC, wall definitions
  0x10C64}`;
* section 1 (offset 0x11154, 7,740 bytes): a `PVX\0` block of 14 entries. These are the
  occluder volumes that `Miyama_UpdateOccluderFades` 0x1D6140 reads (dat + [dat + 4]) for
  the 14 fades in `g_dwMiyamaOccluderFadeTable` 0x742CBC. The converter's LNK sections
  1-5 copy DOA2U's sections as they are, so this comes across. The port must read it from
  the converted dat's section 1.

There is no raised or other ground.

### One area

`SetupFloorAndWalls` 0x143B10 sends all five ids to **`SetupGround_Miyama` 0x13FA30**:
straight stores, so `replay_ground` can replay it. `SetupSubStage` 0x144660 sets
SubStageID = TransitionID, and nothing in the Miyama code changes either. Miyama has **no
tiers** and **no links to other stage ids**. The only thing that moves between ids is the
Tengu season change (below), and it is dead in DOA3.

| | |
|---|---|
| Cell, height scale, ref y | 0.25, 1024, -2.77 |
| x, z | -22.25..20.75, -27..21 (173 x 193 = 33,389 cells) |
| Floor values | 0 (2,062 cells, x -9.5..8, z -14.5..7.5), 8 (2,045, x -8.25..7.25, z -14.5..6.25), 15 (29,282: outside) |
| Walls (158) | 0x10 x31, 0x17 x85, 0x1A x18, 0x1F x1, 0xFE x23 |

The heights below use the guide's formula `(cell & 0xFFF) / 1024 + ref + 1.0`, with 32
samples along each wall (scratch script `agents/miyama/wallh.py`):

| DOA2U type | Count, length | Height | DOA2U behaviour | DOA3 type |
|---|---|---|---|---|
| 0x10 | 31, 17.6 | 0.29-1.11 | wall, no splat | 8 |
| 0x17 | 85, 35.3 | 0.46-1.53: 67 all under 1.2, 15 all over, 3 crossing (15, 26, 97) | splat; low under 1.2 | cut at 1.2 (`ground_out`, as Yozakura): low parts 0x14, tall parts 0xA |
| 0x1A | 18, 8.4 | 0.56-1.45 | **always low** (IsLowWallSplat 0x1062E0) | 0x14 (its height does not matter) |
| 0x1F | **1** (wall 156: x -4.15..4.53 at z 7.34, 8.69 long) | 1.23-1.47 | splat; **always low on Miyama** (0x1062E0: 0x1F / 0x20 on 0x12, 0x3F-0x41), although it is taller than 1.2. This is the rope, see `Miyama_RegisterChainImpact` | 0x14 low; or 0x15 if DOA3 treats it the same (then the host can tell the rope from the 0x1A walls by its type). Otherwise use the wall's index or position |
| 0xFE | 23, 143 | — | outer bound | 0xFE |

Under DOA3's rule (decision 0.1), every low wall gets DOA3's bend-over reaction (row 7)
and its close splat. Check `IsFullWallSplatType` 0xAB240's default case for the new id
(guide 8.4 step 4).

**Floor mapping (by behaviour, guide 8.3).** There are no specials (5 / 6 / 7 / 10 / 13),
so there are no fall edges or damage floors.

* Dark, spring and fall:
  * 0 -> DOA3 0;
  * 8 -> DOA3 0 or 4. Not 8: DOA3 would splat on it. Value 8 is spring's flower or grass
    footstep surface (9); everywhere else it reads as ground;
  * 15 -> DOA3 8 (outside).
* **Winter differs.** `FUN_0014B400` (the floor type for DOA2U's slip test) returns 9
  (slippery) for every ground value up to 14 on id 0x41. The only exception is inside the
  Tengu sphere, which is dead. So winter's ground is all DOA3 6 (snow, slips), and 15
  stays outside.
* So the **converted floor depends on the season**, though the DOA2U dat is shared. Either
  convert twice (one T: dat for dark / spring / fall, one for winter), or rewrite the
  grid's material bits after load from the kept DOA2U copy (`s_floor2u`). Footsteps keep
  reading DOA2U's values from `s_floor2u`.

## How DOA2U picks the season

**Miyama is not on DOA2U's Stage Select.**

* The select rows (0x6E22A4, rows 0-15 singles and 16-20 Tag; span table {0,16},{0x10,5};
  row 21 Random) have no Miyama row.
* It is in neither random pool: singles 0x692BD0 (21 ids) and Tag 0x692BC8.
* It has no companion stage (CompanionStages 0x695978 = 0xFF for all four ids).

DOA2U reaches it **only in Story mode**:

* `StoryModeDefs` 0x692658 (0x54 per story id; CharacterIDToStoryID 0x6959C0; 12-byte
  StoryModeStageProperty entries, StageID at +6). Every story's final fight is Tengu
  (fighter 0x11) on **Miyama dark 0x12** (cutscenes 0x69 / 0x6B). Stories 3 and 5 have a
  mid-story fight on **Miyama fall 0x40** (cutscene 0x4B).
* `GetStageIDToLoad` 0xC7C80 returns StoryModeStageList 0x8A3A30[GameModes::Common::Stage
  0x8783EC], built in Setup 0xC6D40. `RandomizeStageList` 0xC4610 can swap a stage for one
  in its equivalence group (0x693370; the Miyama group is {0x12, 0x1B, 0x3F, 0x40, 0x41} at
  0x693360).
* **Spring and winter are reached only mid-fight**, through the Tengu season change:
  * `Miyama_ProcessTenguSeasonChange` 0x1E33E0, called from StageUpdateTask at 0x14C63B,
    runs while `Stage_IsTenguFightActive` 0x1DEEB0 holds (Story, battle running, a CPU
    Tengu alive, stage in `g_abMiyamaSeasonStageIds` 0x7479D0 = {0x12, 0x3F, 0x40, 0x41}).
  * Tengu's move 0xDB starts the timer 0x7479DC. The origin is Tengu's bone
    (0x7479E0 / E4 / E8).
  * Frame 0x32: a per-season SE (FUN_0026A770(1, 0x93 / 0x20E / 0x217 / 0x21D)) and a
    camera shake.
  * Frames 0x32-0x77: `Miyama_RenderNextSeasonToTexture` 0x1E3110 and
    `Miyama_DrawNextSeasonScene` 0x1E1BA0 draw the next season into texture 0x747A08.
    `Miyama_DrawTenguSeasonChangeOverlay` 0x1DF650 blends it full-screen, and
    `Miyama_DrawTenguSeasonChangePreview` 0x1E2900 shows the new season's ground scatter
    inside the growing sphere (`Stage_GetTenguExpandingSphere` 0x1DFE80).
  * Frame 0x6C: a fade (FUN_000A9820).
  * Frame 0x78: LoadAndSetStageBlocking(next) and InitStageCollisionData.
  * Frame 0x7C: the next season is picked at random among those not yet visited (flags
    0x747A24..27) and ForceStageLoad'ed into the other slot. The id is held in 0x7479D8.
  * Frame 0x8C: done.
* All of this needs Tengu, who is not a DOA3 fighter, so it is **dead in DOA3**. The Tengu
  whirl particles (`Miyama_TenguWhirlPool_*` 0x1DFF60-0x1E0170,
  `Miyama_UpdateTenguWhirlParticles` 0x1E2C80) and FUN_001DFF00 (from the CPU AI) are dead
  too.

### Recommendation: one DOA3 stage id, the season a host-side variant

DOA3 has 14 free stage ids. Four of them for one ground is costly, and everything that
tells the seasons apart is DOA2U data picked by DOA2U id. So:

* **one DOA3 id**, `StageDef` with **4 variants**. Each variant carries:
  * its DOA2U id (lights, fog, fighter lights, reverb, SE row, wind block, footstep
    function);
  * its xpr and env T: names;
  * its Init / UpdateAndDraw / Lifecycle in miyama.c;
  * its floor mapping (winter).
* **The season choice.** DOA3's Stage Select already has per-row variants:
  * the row bytes +1..+3 hold three ids, and the row's variant index (0-2, default 1) is
    moved by pad bits 1 / 2 in FUN_000D83B0;
  * 0xCD760 / 0xCD790 allow a move only when the neighbouring ids differ;
  * FUN_000CD700 returns the row's id for the variant;
  * DOA3 row 2 uses it today (ids 0x38 / 0x47 / 0x47).

  With one id, those tests stop the cursor. A hook on 0xCD760 / 0xCD790 / 0xCD700 for the
  Miyama row can step a host season index 0-3 instead. That gives four positions where
  DOA3 allows only three, and the same id.
* **Automatic picks** (Random, Arcade, Survival and the like): pick the season at random,
  or rotate it. This is the user's choice.
* **Loading.** A variant change with the same id must force a reload. Watch
  g_awLoadedStageBySlot and the preload by id: a preloaded "same id" with another season
  must not be reused. The T: names change per season, so the provider must hand out the
  current season's files.
* The **alternative**, four DOA3 ids sharing one dat (or three ids, with DOA3's 3-position
  row as it is and one season dropped or put on its own row), needs no select hook and no
  reload rule. It costs 3-4 ids.

**Category.** DOA2U offers Miyama in neither singles nor Tag (Story only), so the user
decides (rule 8). Suggestion: singles and Tag. It is an open, flat arena with no props and
no tiers, so nothing stops Tag.

## Stage Select

* **Row.** None in DOA2U. Copy a template row as `yoz_names_init` does.
* **Art.** In `spStgsel.xpr` (datahdd.afs 223), not referenced by any DOA2U row:
  * the name sprite **0x5003D** ("THE MIYAMA", texture 1, rect 0,98-205,112), shown whole as every imported stage's;
  * the preview **0x5000E** (texture 6, rect 0,0-90,64): the **fall** view. There is only
    one preview, so all seasons share it unless the host tints or swaps it.

  `doa2u_stage_select_art` finds art only through select rows (X_STAGE_SELECT_COUNT 14).
  It must accept explicit sprite ids (shared-core change).
* **Flyby.** 0x63FC90 + id * 8 gives the same list for all four ids: 0x63FC44, 1 script
  (id 0x30). DOA2U never shows Miyama in its menu scroll, so there is no DOA2U reel to
  match. Use the season's own drawing with fight-only behaviour off:
  * the occluder fades are not updated in GAME_STATE_MAIN_MENU / ATTRACT, so they stay at
    1 (opaque); they are also forced to 1 in camera mode 6;
  * the rope collision runs only on fighters shown;
  * the leaves, petals and snow spray need fighters, so none appear;
  * the falling leaves, snowfall, rain and lightning run.

  No Miyama function calls IsStageSelectFlybyRunning 0x35D70.

## Effect inventory

DOA2U draws through Init / UpdateAndDraw / Lifecycle and draw slots 1 / 3 / 5 (the
"extra" passes in each season's UpdateAndDraw). All seasons set `Miyama_StageBaseMatrix`
= World * T(0, 1, 0) (`Miyama_LoadStageBaseMatrix` 0x1DE7C0) and the camera billboard
matrix 0xE321E0.

**Work memory.** Rule 11.1: allocate your own. DOA2U carves work memory out of the stage
buffers:

* StageDataAddresses[slot][0] + 0x12FA0, just past the 0x12F90-byte dat (the offset
  history, the spring scatter: `Miyama_SetupSpringScatterForSlot` 0x1DE330);
* + 0x14FA0, + 0x1CFA0 and + 0x1DFA0 (spring);
* + 0x22FA0 and + 0x4AFA0 (winter deform and spray);
* [1] + 0x5F0000, inside the xpr buffer (dark / fall: rope buffers);
* [2] + 0x2EED0 (the Tengu whirl pool: dead).

DOA3's stage buffers are laid out differently, so every one of these becomes a host or
own-guest allocation.

| Effect | DOA2U | Fight / cutscene | Proposed DOA3 / host mechanism | State |
|---|---|---|---|---|
| **All seasons** | | | | |
| Wind ring (feeds leaves, snow, rope, fog) | 0x26B300 picks the block 0x7ADB80[id]; 0x26B130 sets it up; ring 0xE5AA40 (64 vec4), sampled by FUN_0026BB80 | fight | move yozakura.c's X_WIND port into d2s with a block per variant (0x7ADA7C dark/spring/fall, 0x7AD604 winter) | ported: `d2s_fx_wind_reset(DOA2U id)` per round, `_step` each live frame (miyama.c wind_frame) |
| Offset history (wind offsets for effects) | `Miyama_ClearOffsetHistory` 0x1D4120, `Miyama_PushOffsetHistory` 0x1D42E0 (slot pointer 0xE321D0, 320 vec4), FUN_001D54C0 (wind strength flag 0xE3261C) | fight | miyama.c, host array | ported: 320 samples, host (s_hist), x / z halved |
| Occluder fades (14 objects fade when between camera and fighters) | `Miyama_UpdateOccluderFades` 0x1D6140 on the dat's PVX section, once a frame (0x1D7380), `Miyama_ResetOccluderFades` 0x1D6120, `Miyama_GetOccluderFadeAlpha` 0x1D3C30, table 0x742CBC; not updated in menu / attract; 1 in camera mode 6 | fight (opaque in menus) | miyama.c, reading LNK section 1 | ported (update_fades, `d2s_occluder_clear` on LNK section 1). Camera state 6's "all 1" not mapped |
| The rope (a physics rope mesh fighters push; the 0x1F wall's rope shakes on a splat) | `Miyama_SetupSpringChainBuffers` 0x1D6560, `Miyama_SimulateSpringChain` 0x1D68F0, `Miyama_SpringChainPushNodes` 0x1D67F0, `Miyama_DeformSpringChainMesh` 0x1D6C50, `Miyama_CollideFightersWithSpringChain` 0x1D7520 (12 bones, table 0x7441CC; impacts radius / push 0x74436C / 0x744368), `Miyama_UpdateSpringChain` 0x1D7A50, `Miyama_ResetSpringChain` 0x1D74A0, draws 0x1D5260 / 0x1D5390; impacts `Miyama_RegisterChainImpact` 0x1D5210, `Miyama_TickChainImpactTimers` 0x1D6510, `Miyama_ClearChainImpactState` 0x1D51F0; per-season object (fall 0x25, spring 0x37, winter 0x14, dark set in `MiyamaDark_CreateStageWork` 0x1D6F70); tables 0x7440E8, 0x7442C0-0x744308 | fight | miyama.c: host node arrays and double-buffered vertex copies; bones from DOA3's skeleton; impacts from DOA3's splat (Player +0x40 -> 1) on the rope wall | ported: params 0x744258, chain 0x7442C0, bones 0x7441C8; the vertex buffer deformed in place (no double buffer); impacts by `mi_event` and by watching Player +0x40 (DOA2U wall type 0x1F / 0x20 within 1.5); replay bytes `mi_replay` (played back by `impacts_sync`; DOA2U's step and rewind rules, Replays) |
| Stage SEs, ambience | SE rows above; stop lists 0x744388 / 0x745520 / 0x746730 / 0x7479C0 (`Miyama*_StopStageSEs`, when the stage task's +0x87 flag is set) | fight | yozakura.c's se_* interpreter via d2s (as Koku An); **blocked on the bank size**, see Risks | core's interpreter on dark's row; stop lists: the core's SE reset (StopStageSEs runs only when the stage is left) |
| Footsteps, body falls | the surface functions above | fight | d2s footsteps on `s_floor2u`; winter surface 8 also gets DOA2U's second body-fall sound (game SE 84, as Koku An) | ported: `mi_surface` by season (winter's second body-fall sound not done) |
| Reverb rooms | above | fight | `doa2u_room` translation, a `g_stage_rooms` row per season (or set at load from the variant) | dark's rooms (core); seasons need the variant's rooms (core) |
| Lights, fog, fighter lights | rows by DOA2U id | fight | d2s with the variant's DOA2U id | dark: core rows + miyama.c; seasons: miyama.c applies the season's light / fog rows; fighter lights need the variant (core) |
| Fighter shadow lift on snow | FUN_00062920: 0.15 above the ground on winter (0.08 elsewhere) | fight | DOA3 draws its own shadows; as Koku An, put them onto the snow (d2s_deform) | not done (winter) |
| **Dark (storm, night)** | | | | |
| Light and fog animation (fog end shortened by the wind) | `MiyamaDark_AnimateLightsAndFog` 0x1D5550 (lights 0x6CB278, fog sin terms 0x744370-0x744384) | fight | miyama.c, through d2s_apply_lights / d2s_apply_fog | ported (lights_and_fog, `mi_fog`). It is the fog **start** that moves: row start - wind * 600; colour (sin + 1) * 20 + 30 |
| Lightning: 2 random sources, bolts, sky flash, light flash, thunder | `MiyamaDark_ProcessLightningTimerA` 0x1D50A0, `...TimerB` 0x1D5E00, `MiyamaDark_SpawnLightningBolt` 0x1D5C70 (0x743FE0, SE record 0x8C), `MiyamaDark_TickLightningBolts` 0x1D4E70, `MiyamaDark_DrawLightningBolts` 0x1D4F10 (0x743F68 / 0x743FD4, object 0xE4, additive), `MiyamaDark_DrawSkyFlash` 0x1D50E0 (object 0xE0, 75 x 55, curve 0x743F78), `MiyamaDark_BlendLightningLight` 0x1D5E60, `MiyamaDark_ClearFlashEntries` 0x1D4E40 | fight | miyama.c; host RNG, live frames only | ported (spawn_bolt, lightning_frame, bolts_tick, bolts_draw, sky_flash). The objects are 0x3A / 0x3B / 3 / 4 (0x743FD4), flash 0x39, sky 0x38 (the 0xE0 / 0xE4 above are byte offsets). The light blend 0xE32640 / 44 is never read: no light flash exists. **2026-12-12:** the sky flash quad is sized by `d2s_screen_quad` from DOA3's view / projection (DOA2U's 75 x 55 by sin(fov / 2) is for its 4:3 camera and left parts of DOA3's screen bare; see BURAIZENIN_PORT.md row 10) |
| Lightning at fixed cutscene frames (0x1D, 0x69-0x6A) | in 0x1D5E00 / UpdateAndDraw | cutscene-only | not ported | not ported (cutscene) |
| Glow objects with UV scroll | `MiyamaDark_ScrollAndDrawGlowObjects` 0x1D45C0 (0x743E88; UV scroll 0x286620; additive) | fight | miyama.c | ported (glow_objects: 0x49-0x4D scrolled, 12 objects 0x55-0x60 additive) |
| Translucent object table (15 groups, alpha / additive) | `MiyamaDark_DrawTranslucentObjectTable` 0x1D3C50 (0x742D98, 0x742E88, 0x742EA8; flagged draw 0x288C00) | fight | miyama.c, per-material blend / z write (rule 9) | ported (object_tables / draw_table: 40 + 5 + 13 entries) |
| Object 0x1F instances | `MiyamaDark_DrawObject1FInstances` 0x1D4540 (0x742F4C) | fight | miyama.c | ported (object_1f; rotations are i32, not floats) |
| Scrolled opaque objects | `MiyamaDark_DrawScrolledOpaqueObjects` 0x1D4700 | fight | miyama.c | ported |
| Drift grid | `MiyamaDark_InitDriftGrid` 0x1D4B50, `MiyamaDark_UpdateDriftGrid` 0x1D4CC0 (FUN_001D4D40) | cutscene 0x69 only | miyama.c | **cutscene-only** (0x1D4CC0 runs only in 0x1D7730's cutscene 0x69 branch): not ported |
| Particle pools (3000 + 60) | `MiyamaDark_ProcessParticles` 0x1D5790, `MiyamaDark_ProcessParticlePool` 0x1D4750, `MiyamaDark_DrawParticlePool` 0x1D49A0 (object +0x38) | cutscene 0x69 only | miyama.c, host pools | **cutscene-only** (drawn only in cutscene 0x69): not ported |
| Billboard particles (800) | `MiyamaDark_DrawBillboardParticles` 0x1D4AB0 (0x742F08) | cutscene 0x69 only | miyama.c (d2s_points_* or quads) | **cutscene-only**: not ported |
| Rain lines | `MiyamaDark_DrawRainLines` 0x1D5800 (0x743F48, DrawVerticesUP lines) | cutscene 0x69 only | miyama.c, host vertex buffer | **cutscene-only** (0x1D5800 only from 0x1D7730's cutscene 0x69 branch): not ported |
| Rain splashes | `MiyamaDark_ProcessRainSplashes` 0x1D5AE0 (FUN_001D5A40), `MiyamaDark_DrawRainSplashes` 0x1D5B30 (object 0x9C) | cutscene 0x69 only | miyama.c | **cutscene-only**: not ported |
| Post glow (downsample target) | `MiyamaDark_ApplyPostGlow` 0x1D7730 (slot 5: SetStageGlowParams, ApplyStageGlow), StageSlot_InitDownsampleTarget in Init, `MiyamaDark_DrawSkyFlashAndGlow` 0x1D7A30 | fight | host post glow (d3d8_post_glow.c) driven by DOA2U's parameters; a shared-core piece | ported: `mi_late` -> `d2s_fx_glow(0.05, 0.3, 3)` ({3, 3, 0.05, 0xE32650 = 0.3}); needs k_g.late |
| Extra objects 0x3E-0x43 (slot 1) | `MiyamaDark_DrawExtraObjects3Eto43` 0x1D3B80 | fight | miyama.c | ported (the frame's last list, after the fighters) |
| Stencil state around stage draws | `MiyamaDark_ToggleStencilState` 0x1D7310 | fight | check against DOA3's stencil (shadows) first | not ported: 0x1D7310 sets and restores the same states (no effect) |
| Cutscene 0x6D fade | `MiyamaDark_ApplyCutscene6DFade` 0x1D6DE0 | cutscene-only | not ported | not ported (cutscene) |
| **Fall** | | | | |
| Falling leaves (5 x 150, wind-driven) | `MiyamaFall_InitFallingLeaves` 0x1D7DE0, `MiyamaFall_ProcessFallingLeaves` 0x1D7F60, `MiyamaFall_DrawFallingLeaves` 0x1D8070 (objects 0x744750, instanced 0x287F10), `MiyamaFall_ProcessFallingLeavesFrame` 0x1D8160 | fight | miyama.c | ported (leaf_init / leaves_step / leaves_draw / leaves_reset; drawn one by one, not instanced) |
| Leaves kicked up by feet (125) | `MiyamaFall_ProcessKickedLeaves` 0x1D92D0 (`_FillKickedLeafTrail` 0x1D81D0, `_RecordKickedLeafTrail` 0x1D82E0, `_MoveKickedLeaves` 0x1D8560, `_DrawKickedLeaves` 0x1D86D0, `_ProcessLeafKicks` 0x1D90B0, `_SpawnKickedLeaves` 0x1D8D00; bones 0x744764 {1, 2, 3, 9, 5, 11}; 0x744770, 0x744788); reset `_HandleKickedLeafReset` 0x1D8B40 / `_ResetKickedLeaves` 0x1D8510; off in cutscenes, reset on camera cuts | fight | miyama.c on DOA3 bones | ported (kicked_leaves: trail, kicks, flight, landing, draw one by one; DOA2U's dz = x - old z kept) |
| Placed objects (7 x 0x1E, 79 x 0x1D on the ground) | `MiyamaFall_DrawPlacedObjects` 0x1D89B0 (0x7447A4, 0x7448A8) | fight | miyama.c | ported (instances; 0x1D's records start at 0x7448A0) |
| Additive objects 0x53 / 0x54 | `MiyamaFall_DrawAdditiveObjects` 0x1D8960 | fight | miyama.c | ported |
| Sun and lens flare (D3D visibility test) | `MiyamaFall_DrawSunObject` 0x1D8830 (object 0x144), `MiyamaFall_TestSunOcclusion` 0x1D8890 (0x2775B0), `MiyamaFall_DrawSunLensFlare` 0x1D88F0 (0x276EE0; 0x744568-0x74459C, 0x7445C8); reset 0x276910 | fight | shared lens-flare core (to write; many DOA2U stages use it), host occlusion query | ported on `d2s_fx_flare_*` (occlusion in mi_draw, draw in mi_late); sun object 0x51 after the fighters |
| Scenery, fades, fog | `MiyamaFall_DrawScenery` 0x1D9350 (0x7443B0, 0x744488, 0x744518, 0x744730; fog 0xE326DC) | fight | miyama.c | ported (fall_scenery: modes 6 / 7 turning objects, fog 0x744730 for the middle table) |
| Lifecycle setup | `MiyamaFall_CreateStageWork` 0x1D7D20 | load | miyama.c load hook | ported (fall_create) |
| **Spring** | | | | |
| Ground scatter (grass, flowers) | `Miyama_SetupSpringGroundScatter` 0x1D9CD0, `Miyama_CullSpringGroundScatter` 0x1DC630, `Miyama_DrawSpringGroundScatter` 0x1DCAF0, `MiyamaSpring_CullGroundScatterCells` 0x1DA120 (TestSphereVisibility, heap sort), `MiyamaSpring_DrawGroundScatterCells` 0x1DA540 (0x2890F0) | fight | miyama.c | ported (scatter_setup / _cull / _draw: 25 clumps x 14 + 52 fixed, far first, fade in / out by 0.2; into the frame's last list, so the near ones keep the depth test where DOA2U uses ZFUNC ALWAYS) |
| Chain objects (6) | InitStageChainObjects 0x263EC0 on 0x745E20, update `ProcessStageChainObject` 0x264010 via `MiyamaSpring_ProcessChainObjects` 0x1DA7A0 | fight | a shared chain-object port (Dragon Hill 0x20D660 uses it too) | ported locally (chain_load / chains_init / chain_update, `TODO d2s_fx: move to shared`): objects 0x27-0x31 (the scatter's grass and flowers) sway on the wind; vertices written at DOA2U's byte offsets |
| Scenery, fades | `MiyamaSpring_DrawScenery` 0x1DCDB0 (0x745E48, 0x745F20, 0x745F98) | fight | miyama.c | ported (spring_scenery; cutscene 0x38's sky 0x50 left out) |
| Objects 0x26 x7 | 0x746270 (`MiyamaSpring_DrawObject26Instances` 0x1DA720) | fight | miyama.c | ported (instances) |
| Additive objects 0x67 / 0x68 | `MiyamaSpring_DrawAdditiveObjects` 0x1D9C80 | fight | miyama.c | ported |
| Petals: foot trail, kicked by a fast foot, burst on landing | `MiyamaSpring_ResetFootTrail` 0x1DBEF0, `MiyamaSpring_RecordFootTrail` 0x1DBF70 (10 frames x 6 bones 0x746B3C), `MiyamaSpring_SpawnKickedPetals` 0x1DE0D0 (FUN_001DD960, FUN_001DDD80; 0x746B48), `MiyamaSpring_ProcessPetals` 0x1DC200, `MiyamaSpring_DrawPetals` 0x1DC450 (instanced, objects 0x746B78 {0x33, 0x34, 0x35}); 0x746B60; `_SpawnGrassKickPetals` 0x1DD960, `_SpawnShedPetals` 0x1DDD80, `_ResetPetals` 0x1DC1A0 | fight | miyama.c on DOA3 bones | ported (foot_*, petal_kick / petal_shed on DOA2U floor 8, petals_move on the wind history, petals_draw) |
| Texture swap in / out of cutscenes | `MiyamaSpring_SwapCutsceneTextures` 0x1DCCE0 (0x746260, 0x746B84 / 0x746B88, 0x286330) | fight state only | keep the fight textures | not needed (fight textures kept) |
| UV / material setup on objects 7, 8, 9, 0xBF | `MiyamaSpring_CreateStageWork` 0x1D9B00 (FUN_002863E0, SetXPRObjectRenderFlags) | load | miyama.c load hook; 0x2863E0 is ScaleXPRObjectBoundingSpheres (ported in miyama.c scale_spheres) | ported (spring_create; Tengu's pool left out) |
| Cutscenes 0x45, 0x54 | FUN_001DA840 / 0x1DD8F0 ..., FUN_001DBE90 ... | cutscene-only | not ported | not ported (cutscene) |
| **Winter** | | | | |
| Fog colour and density animation | `MiyamaWinter_AnimateFog` 0x1DE850 (0x7477DC-0x7477EC) | fight | miyama.c via d2s_apply_fog | ported (winter_fog; `mi_fog` gives it) |
| Light set | 0xE33AA8 | fight | d2s lights | nothing to port: AnimateFog saves the active lights there and UpdateAndDraw puts them back after cutscene 0x74; in a fight they are the season's row (applied) |
| Objects 0x13 x7 | 0x7476D8 (`MiyamaWinter_DrawObject13Instances` 0x1DE7D0) | fight | miyama.c | ported (instances) |
| Scenery, fades | `MiyamaWinter_DrawScenery` 0x1E02D0 (tables 0x746BA8, 0x747210, 0x7473B8 of 20 bytes; ZBias) | fight | miyama.c | ported (winter_scenery: the sway shear, modes 1-8, ZBias 1 through DOA3's 0x1DE390, put back to 0). **2026-12-12:** mode 8 is DrawObjectEx(obj, 0x700, 1.0), whose routing row 7 (0x7B0288 + 0xE0) draws every material at once; the port drew it with `opaque` (0x17D900), which queues alpha-word 1-3 materials to the flush, after ZBias is back at 0, so they z-fought. Now `d2s_draw_now` (0x17DF00, all materials at once) |
| Deformable snow | CreateDeformGround (config 0x747990) in `MiyamaWinter_CreateStageWork` 0x1E01A0; StartDeformGroundRound; ProcessDeformGroundFrame; SetDeformGroundDisabled; FUN_00272060, FUN_00273C90 | fight | **d2s_deform.c** (already shared, written with Miyama winter in mind) | ported (setup at the load, reset each round, update on live unpaused frames) |
| Snow spray | CreateSnowSprayPool(0, 0x747980, ReturnZero), ProcessSnowSprayFrame, BuildSnowSprayMatrices, ClearSnowSprayPool, draw 0x26F720, setup 0x26F850 | fight | move kokuan.c's spray_* into the shared core | ported on `d2s_fx_spray_*` (mode 0, 0x747980, a floor callback returning 0 as ReturnZero) |
| Snowfall | `MiyamaWinter_InitSnowfall` 0x1E0AF0, `MiyamaWinter_ProcessSnowfall` 0x1E0CF0, `MiyamaWinter_ProcessSnowfallCameraJump` 0x1E12D0 (with 0x1E1200), `MiyamaWinter_DrawSnowfall` 0x1DEAA0 (0x747978 / 0x74797C, 0x7477F8-0x747800); slot 3 FUN_001E30A0 | fight | miyama.c through d2s_points_* (as Koku An's snowfall) | ported (wsnow_*: 300 flakes, White Storm's respawn 0x1A5320, camera jumps; a guest buffer of our own instead of object 0xE's VB; drawn in `mi_late`) |
| Slippery ground | FUN_0014B400 (all ground slippery) | fight | ground conversion (winter: DOA3 6) | the core's winter floor map (rollback.487) |
| Render flags | FUN_001DEDE0 (SetXPRObjectRenderFlags) | load | miyama.c | ported (objects 0xD, 1, 2; its 64-entry block is cutscene 0x74's) |
| Cutscene 0x74 | `MiyamaWinter_ProcessCutscene74` 0x1E1340 | cutscene-only | not ported | not ported (cutscene) |
| **Tengu only (dead in DOA3)** | | | | |
| Season change mid-fight | see "How DOA2U picks the season"; also 0x1DF170-0x1DF5B0, 0x1DFB70-0x1DFD70, 0x1E2120 / 0x1E22F0 / 0x1E2710 (0x747C10-0x747E68) | — | not ported (design option only) | not ported (no Tengu in DOA3) |
| Tengu whirl particles | 0x1DFF60-0x1E0170, 0x1E2C80 (models 0x747E80 / 0x747EE8 / 0x747F48 / 0x747FB0) | — | not ported | not ported (no Tengu in DOA3) |

These helpers were seen but not identified: 0x1D3200, 0x1D35B0, 0x1D3730, 0x1D3770,
0x1D37A0, 0x1D39D0, 0x1D4D40 (drift grid), 0x1D5720 (rope reset), 0x1D5A40, 0x1DEA90,
and the draw wrappers 0x1DEF70 / 0x1DEFF0 / 0x1DF070 / 0x1DF0F0. They belong to the
features above. Read them while porting their feature.

**Reflections:** none. MirrorMatrixTranslation in the rope code is a matrix helper, not
a reflection.

## Interaction rules and danger zones

Survey of every DOA2U function that tests the Miyama ids:

| Rule | DOA2U | DOA3 counterpart and plan |
|---|---|---|
| Rope walls 0x1F / 0x20 always low | IsLowWallSplat 0x1062E0 | convert wall 156 to DOA3 0x14 (or 0x15); DOA3's low-wall path (decision 0.1) |
| Rope shake on a splat into 0x1F / 0x20 | ProcessWallSplatAndSlamEffects 0x107C00 (cases 2 and WallSplatState 1 / 4) -> stage event FUN_0014A380 -> `Miyama_RegisterChainImpact` 0x1D5210 | host: on DOA3's splat (Player +0x40 -> 1) with the nearest wall = the rope wall (g_abWallHitType 0x9B2894 / wall index), register the impact |
| Winter: all ground slippery | FUN_0014B400 | floor material 6 (winter only) |
| Footsteps by season | 0x14A4C0 -> above | d2s footsteps |
| Stage fall damage | FUN_00101EC0: the default 0x14 for all Miyama ids | DOA3's default; nothing to do |
| CPU: no sidesteps on Miyama (except Tengu) | `IsCurrentStageMiyama` 0x12D20 in FUN_00013BA0 and FUN_000154B0 (moves 0x1F-0x22 skipped) | DOA3's AI is its own; not ported (note to the user) |
| Shadow lift on snow | FUN_00062920 (winter 0.15) | see the effect table |
| Fighter effect blend | FUN_00064170 (from DrawFighterModel; spring / fall use an additive destination) | fighters are DOA3's; not ported |
| Dead cases | FUN_0014C0B0 (returns the same value in every case), FUN_0027E080 / 0x27E790 / 0x27FBF0 / 0x27FE10 (reached only from Burai Zenin, Safari, Aerial Gardens, Crimson) | none |
| Tengu fight | `Stage_IsTenguFightActive` 0x1DEEB0, 0x1E33E0, FUN_001DFF00 | dead (no Tengu) |

**Danger zones:** none.

* `QueryStageBoundaryAndDangerWalls` 0x105380 has no Miyama case, so the default
  applies: no move-dependent boundary sets.
* `CheckSecondaryFallOverStage` 0x101C00 has no Miyama case.
* There are no fall-over wall types (0x14 / 0x15 / 0x26), no fall-edge floors (5 / 6 / 7)
  and no damage floors.
* So nothing goes into d2s_move_bounds or d2s_secondary.

## Replays

Status 2026-12-22: **ported** (rule 10), compile-checked; not yet seen in game. Until
today the core's save hook sat on Lorelei's own writer (DOA3 0x104090), so `mi_replay`
never had a record; DOA3's replay plays recorded frames, it does not re-run the fight.

DOA2U (Ghidra, DOA2.xbe):

* **Records.** The only Miyama state in DOA2U's replay records is the rope's two impact
  slots. `Miyama_RecordChainImpactState` 0x1D6440 (the end of every season's
  UpdateAndDraw, INTRO / FIGHT / KO / OVER 1-3) writes ReplayData +0x44 (fighter bits:
  slot 0 bit 0, slot 1 bit 1), +0x45 / +0x46 (timers). `Miyama_SyncChainImpactState`
  0x1D73B0 (the start of UpdateAndDraw) puts the played record's (DAT_008A7EDC) back in
  REPLAY (or OVER sub-phase 4) instead of ticking them. The rope's nodes, the leaves,
  petals, snow and lightning are not recorded: they re-run from the replayed fighters,
  or are ambient.
* **The replay's start** is the stage work's +0x87 (ResetStageFrameFlags 0x14C280), which
  is **not** Init: StageWorkReset 0x14C4A0 runs Init only on ResetStageData (a load or
  slot change, DAT_0087AD3A); StoreStageWorkFrameState 0x14B180 clears +0x87. Each
  season's UpdateAndDraw does its own +0x87 part:
  * fall: `MiyamaFall_HandleKickedLeafReset` 0x1D8B40 -> 0x1D8510, the kicked leaves
    and their trail, on +0x87 and while the replay runs backwards (0x8A7ED4);
  * winter: UpdateAndDraw 0x1E3210 on +0x87: FUN_00273C90 (ResetDeformGroundVertices)
    and ClearSnowSprayPool 0x26F290 (called at 0x1E3308);
  * all: `Miyama_SimulateSpringChain` 0x1D68F0 skips the +0x87 frame; the Tengu whirl
    reset (not ported).
* **The rope in the replay.** `Miyama_SimulateSpringChain` runs params +0x18 substeps x
  |g_flStageFrameStep| (GetStageTimeStep 0x14B2A0: the replay's play step, so half the
  substeps at half speed; a rewind still simulates forward), none over |5|.
  `Miyama_CollideFightersWithSpringChain` 0x1D7520 is skipped while the replay runs
  backwards (g_bReplayPlayBackwards 0x8A7ED4).
* **0x8A7BE1** (g_bReplayPlayJumped): in Miyama it only gates the Tengu whirl reset at
  the end of the fall / spring / dark UpdateAndDraw (0x1D9A90, 0x1D9ACB, 0x1DE66E); its
  test at 0x1D8B89 in 0x1D8B40 sits in the non-REPLAY branch and is dead. DOA3's replay
  has no such jump: nothing to port.

The port (miyama.c):

* `mi_replay` (D2S_REPLAY_BYTES): bytes 0-2 as DOA2U's +0x44..+0x46, saved after the
  frame's update (d2s_draw_current, as DOA2U's at the end of its). A played record
  (game logic, before the draw) is kept (`s_rp`) and put back by `impacts_sync` at the
  draw's Sync point, after any reset that draw runs, so the replay's first record is
  not thrown away. In the replay the timers are not ticked and no splat is watched
  (`watch_splats`, `mi_event`: live fights only).
* `replay_reset` on the core's reset when it comes in the replay (d2s.c `replay_start`):
  DOA2U's +0x87 part above, not `stage_init`. The wind history, fades, lightning,
  falling leaves, petals, foot trail, snowfall and chain objects carry on as DOA2U's.
  One change for rule 10: the rope starts the replay at rest (0x1D74A0) instead of
  carrying the KO's swing into frames before the hit; the recorded impacts and the
  replayed fighters swing it.
* `rope_update` / `rope_simulate`: DOA2U's step (`d2s_time_step`), the +0x87 skip, no
  collision while rewinding.
* Fall: the kicked leaves reset while the replay runs backwards (mi_draw).

Left out: the lightning is not in DOA2U's records and continues from the KO's state
(cosmetic, as DOA2U); the spring petals and foot trail carry over the replay's start as
DOA2U's (a kick can show at the first replayed frame where a foot "jumped").

* **The season** is host state and must stay fixed from the stage's load through its
  replays. Do not re-pick it on a replay or on a round reset.
* **Stage SEs:** suppressed by the core in replays; the interpreter resets at the
  replay's start and on the first live frame after SetupFloorAndWalls (guide 13.2).

## Risks, open questions, plan

### Risks and open questions

1. **Ambience banks are far over DOA3's stage-slot buffer (blocker, shared).**
   * The banks are 434,020-504,164 bytes. `SE_BANK_MAX` is 0x36000 (221,184), DOA3's
     slot buffers 0x946320 / 0x97C320. env_MI's waves alone are 504 KB, and its largest
     wave is 129 KB.
   * DOA2U's own sound-bank slots (`SoundBanks` 0x6A2528) are 0x46040-0x960C0 bytes;
     slots 5 / 6 are about 0x96000 (614,400 B).
   * Almost every DOA2U env bank is over 0x36000 (TE, AG, KL, BL, GL, PO, PR, FC, MI*,
     DS, BC, LC, OH, SB, SN). Only NK and NC fit, which is why Yozakura and Koku An never
     met this.
   * The core needs bigger stage SE buffers: relocate the two slot buffers and every
     reader, or give imported stages a host-side bank. Dropping waves cannot fit
     env_MI: three of its waves already pass 0x36000. Which waves the season scripts
     actually play (records of the SE rows) is still to be listed.
2. **The season variant in the core.**
   * StageDef / k_g need per-variant DOA2U ids, files and callbacks.
   * `doa2u_stage_ready`, the provider and `build_se_bank` need the current variant.
   * A forced reload is needed when the season changes under the same id.
   * The select hook is needed for a 4th position.
3. **Winter's floor** differs from the shared dat's: either two converted dats, or a
   post-load material rewrite.
4. **Work memory:** every DOA2U offset into the stage buffers (listed above) becomes an
   allocation of the port's own.
5. **Unknown:**
   * 0x2863E0 / 0x286380 / 0x286330 (texture / material helpers);
   * the identity of the dark drift grid and particle pools (rain mist? fireflies?);
   * the stage SE records and emitters for each row (rows read, records not yet
     dumped);
   * whether DOA3 treats wall type 0x15 exactly as 0x14 for a new id.
6. The preview art exists only for fall.
7. The flyby script is shared, and DOA2U never shows Miyama in a menu, so there is no
   reference reel to compare against.

### Ordered implementation plan

1. Decide id vs variants and the category with the user.
2. **Core:**
   * a variant field (StageDef: per-variant doa2u_id, t_xpr, t_env, afs names,
     callbacks, floor map);
   * the provider and T: names per variant;
   * a forced reload on a variant change;
   * the select-art lookup by explicit sprite id;
   * the select row hook for 4 positions (0xD83B0 / 0xCD760 / 0xCD790 / 0xCD700);
   * season picks for Random and the automatic modes.
3. **Core:** the bank size (risk 1). Without it, Miyama has no ambience, only footsteps.
4. **Ground:**
   * one area, replayed from `SetupGround_Miyama` 0x13FA30;
   * walls: 0x10 -> 8, 0x17 cut at 1.2 (0x14 / 0xA), 0x1A -> 0x14, 0x1F -> 0x14 / 0x15,
     0xFE;
   * floors: 0 / 8 -> 0, 15 -> 8, winter ground -> 6;
   * the PVX section kept.
5. **Shared pieces:**
   * the wind into d2s (per-variant block);
   * snow spray from kokuan.c into the core;
   * the lens-flare core (0x276910 / 0x2775B0 / 0x276D40 / 0x276EE0);
   * chain objects (0x263EC0 / 0x264010);
   * post glow (ApplyStageGlow).
6. **miyama.c, the common parts:**
   * the base matrix;
   * the offset history;
   * the occluder fades;
   * the rope with its impacts;
   * the stage SE stop lists;
   * footsteps, reverb, lights and fog by variant.
7. Fall, the simplest season: leaves, kicked leaves, placed objects, the sun and its
   flare, the scenery.
8. Winter: d2s_deform, spray, snowfall, fog animation, the scenery, the slippery floor.
9. Spring: the ground scatter, chain objects, petals, the scenery.
10. Dark: lightning, rain, particles, glow, the translucent tables, the light and fog
    animation, the post glow.
11. Stage Select reel, Tag / singles, the random and automatic picks; tests per guide 17.

**Effort.** Miyama is about four Koku An-sized code ports, though each season is simpler
than Koku An: no props, tiers or falls.

* the core (variants, select hook, bank size): 2-3 days;
* the ground: 0.5 day;
* common parts: 1-2 days;
* fall 1-2, winter 1-2 (much is shared with Koku An), spring 2-3, dark 3-4 days;
* select, picks and testing: 1-2 days.

Roughly **12-18 days**. Without dark (the storm is the largest), about 9-13 days.

## Shared-function notes for the coordinator

* **SE bank size (0x36000) blocks almost every remaining DOA2U stage.** Nineteen of the
  21 env banks (datahdd.afs 395-415) are over it, all but NK and NC; DOA2U's slots are about 0x96000. Measured above
  (datahdd.afs 395-415).
* `g_awStageEnvBankFileIds` 0x693D90 (label added) is DOA2U's stage id -> env file id
  table (u16, file id - 0x3CE = datahdd.afs entry), read by GetVoiceBankFileId 0xD46F0
  mode 1. Use it instead of guessing env_XX names.
* `GetVoiceBankFileId` 0xD46F0 is misnamed for mode 1 (the stage bank). Plate not changed.
* `IsLowWallSplat` 0x1062E0: Miyama's 0x1F / 0x20 rule is confirmed (ids 0x12, 0x3F-0x41,
  through the 0x3E < id < 0x42 compare).
* `FUN_0014A380` (the stage-event switch on wall splats, from 0x107C00) dispatches
  per-stage wall-hit handlers: Downtown, Great Wall, Biolab, Safari, Shrine, Crimson,
  Opera, Demon's Church, Dragon Hill, Suspension Bridge, Aerial Gardens, White Storm, and
  Miyama -> 0x1D5210. Every stage port with a case there needs the same "on DOA3 splat"
  trigger. It is worth a shared d2s hook.
* `FUN_0014B400` (the floor type for the slip test) has a single stage case: Miyama
  winter, all ground slippery.
* `FUN_00062920` (fighter shadow projection) lifts shadows 0.15 on White Storm upper,
  Island, Miyama winter and Koku An transition 2, 0.08 elsewhere.
* `FUN_00064170` (fighter-attached effect objects, from DrawFighterModel 0x5B8EB)
  switches the blend destination by stage (ONE on White Storm, Koku An, Dragon Hill upper,
  Prairie, Island, Safari, Great Wall, Suspension Bridge, Miyama spring and fall).
* `FUN_0014C0B0` decompiles to the same return in every case: dead.
* `FUN_0027E080` / 0x27E790 / 0x27FBF0 / 0x27FE10 have Miyama cases but are reached only
  from Burai Zenin, Safari, Aerial Gardens and Crimson code.
* The DOA2U wind (0x26B300 / 0x26B130 / FUN_0026BB80, blocks at 0x7ADB80[id]) is used by
  many stages and by fighter hair and chains. yozakura.c hard-codes Yozakura's block
  (X_WIND 0x7ADAE4). Move it to d2s with a per-stage block.
* The lens flare (0x276910 reset, 0x2775B0 occlusion pass, 0x276D40 D3D visibility test,
  0x276EE0 draw) is used by White Storm, Dragon Hill, Island, Danger Zone, Great Wall,
  Safari, Suspension Bridge, Crimson lower and Miyama fall. Its results land in the
  misnamed g_abDeformGround + 0x270 / 0x2F0 / 0x370 / 0x390.
* The snow spray port lives in kokuan.c (spray_*), and White Storm, Island and Miyama
  winter need it too.
* DOA3's select-row variant control: FUN_000D83B0 moves it; 0xCD760 / 0xCD790 allow a move
  only between different ids; FUN_000CD700 returns the row's id. A host-side variant
  (several looks under one id) needs a hook there. Other multi-look DOA2U stages
  (Aerial Gardens day / night) could use it too.
* `doa2u_stage_select_art` finds art only through DOA2U's select rows. Miyama (and other
  Story-only or unused stages) need explicit sprite ids.
* Ghidra (DOA2.xbe):
  * renamed and plated: `SetupGround_Miyama` 0x13FA30, `Miyama_RegisterChainImpact`
    0x1D5210, `Miyama_ProcessTenguSeasonChange` 0x1E33E0, and about 55 `MiyamaDark_*` /
    `MiyamaFall_*` / `MiyamaSpring_*` / `MiyamaWinter_*` functions;
  * labels: `g_abMiyamaSeasonStageIds` 0x7479D0, `g_dwMiyamaSeasonChangeTimer` 0x7479DC,
    `g_dwMiyamaOccluderFadeTable` 0x742CBC, the four `g_awMiyama*StopSEs`,
    `g_aMiyamaDarkLightningBolts` 0x743FE0, `g_awMiyamaFallLeafObjects` 0x744750,
    `g_abMiyamaFallObject1E/1DPlacements` 0x7447A4 / 0x7448A8, `g_awMiyamaSpringFootBones`
    0x746B3C, `g_awStageEnvBankFileIds` 0x693D90;
  * not renamed: 0x7479D8 (STAGE_ID type), 0x747980 / 0x747990 (pointer type). The
    server's Hungarian check refused them.

## Shared-core registration (rollback.486): dark only

The shared-core pass registered **Miyama dark (DOA2U 0x12) alone**, as DOA3 stage 0x55
(select row 0x18, dmy.bin bank 38, dip switch `Miyama2U`, miyama.c `mi_`), in both
Stage Select lists (the coordinator's pick: DOA2U has no select row for Miyama; the art
is sprites 0x5003D / 0x5000E). The seasons are not registered. Design for them, when the
port wants them:

* **One DOA3 id with the seasons as host variants.** All four share sMI_dat.bin's
  layout (the four dats are the same size, 77,712 bytes), so one `k_stage` row serves the
  ground. The xpr and env differ: MIAU 209 / env_MIAU, MISM 211 / env_MISM (and
  env_MISP), MIWI 213 / env_MIWI. Give the row a season index the host picks before the
  load (the T: provider serves the chosen season's xpr / env under the same T: names),
  and the rooms 92/166, 93/167, 94/168 by season.
* **Picking the season**: DOA2U picks it from Story / the calendar; DOA3's Stage Select
  has a variant row (`row[1..3]`) but imported rows have none past position 16 (guide
  22.1). The simplest UI is a dip-switch choice or a random pick per fight; a real
  variant row needs the variant-array relocation (guide 23.7).
* Winter maps every floor value to 6 (its own floor map: a per-season `floors` map).

## Port notes (2026-12-08)

* **Dark's rain, rain splashes, billboard particles, particle pools and drift grid are
  cutscene-only.** Their only caller is `MiyamaDark_ApplyPostGlow` 0x1D7730's branch for
  cutscene 0x69 (Tengu's); Init only fills the pools. In a DOA2U fight dark has no rain
  on screen: what it has is the lightning, the sky flash, the fog animation, the glow
  objects and the post glow. The inventory above said "fight": corrected.
* **No light flash.** `MiyamaDark_BlendLightningLight` 0x1D5E60 computes 0xE32640 /
  0xE32644 / 0xE32648 but nothing reads them in a fight (0xE32648 only the cutscene rain).
  Its live part is timer B (the bolts) and the sky flash counters.
* **Object numbers.** The inventory's "object 0xE4 / 0xE0" are byte offsets into the
  object table: the bolt flash is object 0x39, the sky flash object 0x38; the bolts are
  0x743FD4's 0x3A / 0x3B / 3 / 4.
* **The rope** is a 12-node chain along local x (spacing 0.841) whose nodes swing in
  y / z; each vertex hangs from its node at the node's rest y (the sag, -0.125..-0.375)
  turned by atan2(node z, node y) (0x283070 = cos, 0x282FD0 = sin). The port writes the
  deformed y / z into the converted object's vertex buffer in place (the host re-reads
  changed vertex data), from a host copy of the rest positions, instead of DOA2U's
  double buffer. Fighters' bones are DOA3's skeleton with DOA2U's numbers (as Koku An's
  snow and spray).
* **Rope impacts** come from `mi_event` (the core's state edges, once wired) and from
  miyama.c's own watch of Player +0x40 becoming 1 or 4 with DOA2U's wall type 0x1F /
  0x20 within 1.5 (`doa2u_stage_wall_type2u`); the same fighter twice in one frame is one
  impact, so both can run.
* **Randoms**: `d2s_fx_rand` (DOA2U's LCG) reseeded with the DOA2U id at each Init, so
  each round's randoms start alike (the KO replay does not reseed: DOA2U's +0x87 is not
  Init, Replays).
* **Reload detection**: CreateStageWork runs when the slot's xpr changes or when a
  flagged object's first material lost its load-time render flags (a fresh load at the
  same address).
* The wind is stepped by miyama.c on live frames (nobody steps it centrally).
* Fall: the falling leaves are drawn one draw call each (DOA2U instances them by group,
  0x287F10); 750 leaves + 86 placed objects a frame. If that is slow, an instanced
  `d2s_fx` draw is the fix.

## Core changes Miyama needs (for the coordinator)

**Done (rollback.487).** The k_g row is wired. The seasons are served by the provider, with a variant table and a winter floor map. `d2s_variants_looks` (`mi_season_ported` / `mi_set_season`) handles the per-variant tables, SE records, rooms and banks and the slot and bank reload. Stage Select uses 0xD83B0 / 0xCD760 / 0xCD790, and the automatic picks run at LoadStageFiles 0x86120. Surface 8 (snow) was added to Miyama's footstep surfaces. 0xCD700 needs no override: an imported row has its id at +1..+3. Host test: the four seasons' xpr, env and dat, with 6 / 8 floors on winter. See STAGE_IMPORT_GUIDE.md 23.7.

1. **Wire the k_g row** (d2s.c, Miyama's line), fields in order row, env, splat_rec,
   area_rooms, area_slow, boot, draw, surface, fog, props, fighter_lights, late, lists,
   splat_pick, event, head_hit, replay, height:
   `{ 0x18, 38, -1, 0, { 0, 0 }, mi_boot, mi_draw, mi_surface, mi_fog, NULL, NULL, mi_late, D2S_LIST_BOTH, NULL, mi_event, NULL, mi_replay, NULL }`
   * `fog` = `mi_fog`: the animated fog (dark) / the season's row; SetStageFog applies it;
   * `late` = `mi_late`: dark's post glow, fall's lens flare (after the fighters);
   * `event` = `mi_event`: the rope impacts;
   * `replay` = `mi_replay`: the two impact slots (3 bytes).
2. **The season variant** (one id, four looks; `mi_season*` / `mi_set_season` in
   miyama.h are the stage's side):
   * **StageDef**: a variant table on Miyama's `k_stage` row, per variant {DOA2U id,
     afs xpr, afs env, floor map}: dark {0x12, stage_MI.xpr 207, env_MI 404}, spring
     {0x3F, stage_MISM.xpr 211, env_MISM 406}, fall {0x40, stage_MIAU.xpr 209,
     env_MIAU 407}, winter {0x41, stage_MIWI.xpr 213, env_MIWI 408, floors 0..14 -> 6,
     15 -> 8}. The env file ids come from `g_awStageEnvBankFileIds` 0x693D90 (0x3F ->
     1380 = MISM, not MISP). The four dats are byte-identical: one conversion for dark /
     spring / fall, a second with winter's floor map.
   * **Provider**: the same T: names (`@2stgMI.xpr`, `@2sMI_dat.bin`, `@2envMI.wva`)
     serve the current variant's converted files (`doa2u_stage_set_variant(s, v)`).
   * **Before a load of 0x55** (LoadStageFiles 0x86120 / the preload 0x840D0 /
     HandleStageDataLoaded 0xE8A70 for the Stage Select reel): set the provider's variant
     and call `mi_set_season(v)` (it falls back to dark for a season miyama.c has not
     ported: `mi_season_ported`). Keep the slot's variant; when the asked variant differs
     from the slot's, clear `g_awLoadedStageBySlot` for that slot so DOA3 reloads (the
     "same id" must not be reused).
   * **Per-variant tables in d2s**: `s_tab` (lights, fog, fighter lights by DOA2U id:
     0x6C9BF8 / 0x6C9318 / 0x6CF4B8 / 0x6D4D78 + id * stride), `se_tables_load` with the
     variant's SE row (0x3F {23, 29, 29}, 0x40 {24, 30, 30}, 0x41 {25, 31, 31}; records
     518-526, 527-535, 536-541), the bank built from the variant's env, reverb rooms
     46/120 (dark), 92/166, 93/167, 94/168. miyama.c already applies the season's light
     and fog rows itself while drawing; the fighter lights and rooms are the core's.
   * **Stage Select**: row 0x18 (position past 16) has no variant byte. Keep a host
     season index for the row: the 0xD83B0 override steps it with pad bits 1 / 2 (DOA3's
     cursor SE, clamped 0..3, only ported seasons) when the highlighted row is Miyama's;
     0xCD760 / 0xCD790 return "can move" for that row while the index can move; 0xCD700
     returns 0x55 for any index. A change reloads the reel stage (the variant rule
     above). One name sprite (0x5003D) and one preview (0x5000E, fall's view) for all.
   * **Automatic picks** (Random, Arcade / Story, Survival, Time Attack, Team, Watch,
     CPU): a random ported season per fight (fixed through its rounds and replays),
     `mi_set_season` before the load.
   * **Winter's floor**: the second conversion above (all ground DOA3 6, slippery: the
     user's rule, DOA3's slip floor) and winter's second body-fall sound (game SE 84, as
     Koku An's surface 8).
3. Not needed from the core: props, danger, move boundaries, tiers.

## Seasons: what is left

All four seasons' fight effects are ported (`s_season_ok` set for each once its
DOA2.xbe tables read). Left out, with the reason:

* cutscene-only parts: dark's rain / particles / drift grid (cutscene 0x69), spring's
  cutscene 0x38 sky, 0x45 particles (0x1DADD0 / 0xE33A20), 0x54 path (0x1DB8F0 /
  0x1DBE90) and texture swap, winter's cutscene 0x74; Tengu's season change, preview,
  overlay and whirl pool (no Tengu in DOA3);
* **winter's shadow lift** (FUN_00062920: 0.15 over the ground on winter, 0.08
  elsewhere): DOA3 draws its own fighter shadows; lifting them is a core change (Koku
  An's snow has the same need). Not done.
* Divergences kept small on purpose: spring's near scatter items keep the depth test
  (DOA2U draws them with ZFUNC ALWAYS; the frame's last list does not keep a z func);
  winter's ZBias goes back to 0, not to a cached value; leaves and petals are drawn one
  call each, not instanced.

## Hand-test checklist (the user, through the menus)

Setup: Options / dip switches: **Miyama2U on**; offline. DOA2U imported (datahdd.afs,
DOA2.xbe in HDD\D_2U). Logging=1 shows `[MIYAMA] ready: ...` at boot and
`[MIYAMA] loaded: dark (DOA2U 0x12)` at each load.

1. **Stage Select**: "THE MIYAMA" appears in the singles list and the Tag list; the
   preview shows; Random lands on it sometimes; the reel draws the stage with no faded
   (see-through) scenery, lightning flashes in the sky now and then, nothing flickers or
   pops.
2. **Fight (singles)**, Sparring is enough:
   * the scenery is whole; walk behind trees / buildings toward the camera: the objects
     between the camera and a fighter fade out (0.1 a frame) and back;
   * every 4-10 s a bolt: a jagged additive bolt flickers (two shapes), its glow behind,
     the sky brightens for about 1.5 s (fading), **thunder** plays;
   * the glow objects pulse and their textures scroll; the mist / cloud objects
     (0x49-0x4D) scroll;
   * the fog colour drifts slowly (dark red / purple tones), thicker with wind;
   * the bright parts of the frame glow softly (post glow; compare with Yozakura's, much
     weaker: tfactor 0.3, threshold 0.05);
   * the **rope** (the low rope barrier, wall 156 at z 7.3): walk into it: it bends
     away and swings back; knock the opponent into it: it shakes hard for a moment; it
     settles still after a while;
   * footsteps sound (surface 5), ambience (wind, rain loops) plays.
3. **Transparencies**: no black or opaque glow / bolt / flash quads; the extra objects
   0x3E-0x43 draw over the fighters where DOA2U's do (compare with DOA2U).
4. **Replay** (DOA3_SINGLE_WINDOW=0, Logging=1; DOA3_YOZAKURA_STORY=1 for the log lines), each
   season: win a round by knocking the opponent into the rope (wall 156, z 7.3) in its
   last ~4 s, and walk into the rope once before that. In the KO replay:
   * `[MIYAMA] the KO replay starts (<season>): DOA2U's +0x87 part` once, and the core's
     `replay: record ... kept` lines (not `not kept`);
   * the rope is still at the replay's start, bends where the replayed fighter walks
     into it, and shakes hard at the replayed splat's frame (the impact log line shows
     timers counting from the record); in the slowed start it moves at half speed;
   * hold rewind: the rope is not pushed while running backwards, then reacts again;
   * **fall**: no kicked leaves left over from the KO at the start; the replayed feet
     kick them where the fight's did; rewinding clears them;
   * **winter**: the snow is smooth at the replay's start and the tracks press in again
     as the fighters walk (no end-of-round tracks before they are made); no spray left
     over;
   * **spring / dark**: petals and lightning carry on (ambient);
   * the next round starts with the rope still, fades opaque, smooth snow.
5. **Tag** fight on Miyama: same as 2.
6. **Next round**: fades back to opaque, rope still, lightning timers restart.
7. Seasons (after the core's variant work): pick each on Stage Select; fall shows the
   falling leaves, the sun with its lens flare (hidden behind scenery), the turning
   objects; **fall** also: walk / run / kick through the leaf litter near the ground:
   a few leaves (two per foot per frame at most) jump up and settle flat, then vanish
   once off screen.
8. **Spring**: grass and flower clumps sway in the wind and fade in as the camera
   leaves them (none pop in at full strength right at the lens); petals jump off the
   grass (floor 8) when a foot moves fast near it, and a few shed when a foot lifts;
   the 0x26 objects and the additive 0x67 / 0x68 show; the rope works as in dark.
9. **Winter**: the fog colour breathes between white-blue tones and its start moves;
   trees / scenery marked to sway lean gently; snow falls round the camera (point
   sprites, fading in), follows a camera cut; feet press tracks into the snow
   (deformable ground) and kick snow spray; fighters slip (DOA3's slip floor); thunder /
   ambience per the season's SE row. Shadows sit on the undeformed ground (lift not
   ported).
10. Frame rate on spring (402 scatter items + 6 chain objects a frame) and fall (750 +
   125 leaves): if slow, say so (instancing is the fix).

## Offscreen buffers and bloom (2026-12-23)

The rule for every stage is STAGE_IMPORT_GUIDE.md section 29. On this stage:

* **Offscreen buffers** (Xbox size x Reflection resolution):
  * None besides the bloom's.
* **Bloom**: the dark season only: DOA2U's {div 3, threshold 0.05, TFACTOR 0.3 (0xE32650)}, slot 5 (0x1D7730). Ported.
