# Island (DOA2 Ultimate) as a DOA3 stage: research notes and port spec

Follows [STAGE_IMPORT_GUIDE.md](STAGE_IMPORT_GUIDE.md) and the shape of
[KOKUAN_PORT.md](KOKUAN_PORT.md). The stage code is in `doa3/src/game/recomp/island.c`
(prefix `isl_`). Sections 9-12 describe what it does, what is left out, the core changes
it needs and the hand-test checklist. Every Island function and table named here is
named and commented in the DOA2.xbe Ghidra project as well. Each plate comment ends with
a `doa3-recomp: island.c ...` line naming the host function that ports it.

The stage is a tropical beach: sand islets in a ring of shallow water, with deep sea
outside it. It has palm trees that drop coconuts, circling birds, an animated sea
surface, shoreline waves, sun glints and a sun streak, a lens flare, palm shadows drawn
into a texture, footprints in the sand, splashes, droplets and spray. It has **one area**,
no tiers, no fall edges and no breakable walls. The work is almost all effects. Most of
them sit in DOA2U engine modules that no port has needed so far: the draw-list
interpreter, the fade / occluder system, the water module and the lens flare.

## Status

| Step | State |
|---|---|
| 0 Shared core: second section index for the ground, SE limits, bigger SE bank, D2S_COUNT | done by the coordinator (SE_RECS 64 / SE_EMS 192, D2S_SE_BANK_MAX host buffers) |
| 1 Files, T: names, DOA3 id (one of 0x4E-0x5D not taken), file row | done (rollback.486, shared-core pass): DOA3 id 0x54, select row 0x17 (singles), dmy.bin bank 37, dip switch Island2U; `isl_boot` returns 1 once DOA2.xbe's tables load |
| 2 Ground, walls, floor (converter) | done (rollback.486): k_stage row; host test 2026-12-08: 302 x 212, 101 walls (ground in LNK section 1, sections 0 / 2 in place); dat 154,060; bank 653,800. **2026-12-12:** the floor map was never applied: it began with `{ 0, 0 }`, which is `END` to `map_value`, so the shore 8 and the outside 15 reached DOA3 as outside cells, and fighters bounced off them as off a wall (the user's report: between the dry sand and the water, and at the stage's border). The entry is removed; 8 -> 0 and 15 -> 8 now apply, as section 3 says. In DOA2U, 8 is plain ground (no slip, not past the ring) |
| 3 Stage Select row (singles), art, flyby; reverb rooms; lights, fog | core (d2s tables) |
| 4 Sound: bank env_BC.wva + footsteps (water / sand), SE records 249-269 | core SE interpreter; footsteps `isl_surface`; coconut SEs 0x102 / 0x103 through `d2s_se_trigger` |
| 5 Stage code: the effect inventory (section 4) | **written, compiles** (island.c, about 1900 lines); every row done except 11, 17, 21, 26, 30 (section 10). Not yet seen running: the full build was blocked by another stage's file (section 12) |
| 6 Props: 6 palm trees, 12 coconuts; the coconut on the head | written: `isl_props`, `isl_head_hit` (needs the k_g fields, section 11) |
| 7 Danger zones | nothing to do: no Island case in 0x105380 (section 5) |
| 8 Online | off |
| 9 KO replay (rule 10) | written 2026-12-22, compiles (`stage_cc`), not yet seen running: coconuts from each record (DOA2U's sync 0x16B530, interpolated), DOA2U's +0x87 replay-start resets (water, splashes) plus the spray, spray from the replayed steps, the birds' replay path (section 6). Replay SEs need a core call (section 11) |

---

**rollback.491: the sun.** The lens flare drew object 0 for every element, a column
of slivers from the sun down through the screen. The port read the element's object id
(a dword) as a float. `d2s_fx_flare_draw` now reads it as DOA2U does
(STAGE_IMPORT_GUIDE.md 26.4). The fix applies to every flare stage. Checked in a fight
facing the sun and in the Stage Select reel.

## 1. Identity

| | |
|---|---|
| STAGE_ID | `STAGE_ID_ISLAND` 0x31 |
| Files | `StageFileIDs` 0x2D8 / 0x2D9 = datahdd.afs **190 / 191**: `stage_BC.xpr` 6,131,712 bytes, `sBC_dat.bin` **154,456** bytes |
| Dat against the limit | 154,456 < 0x48000 (294,912): fits. The converted dat changes only in its walls (101 vertices lose their y: -404 bytes) and the section layout, so it stays near 154 KB |
| Ambience | `env_BC.wva` (datahdd.afs 411, **563,080 bytes**, 18 waves; wave 5 is a 167 KB stereo loop) |
| Callbacks | `StageDrawFuncTables[0x31]` -> 0x6ECCA0: `Island_Init` 0x16C510, `Island_UpdateAndDraw` 0x16CD40, `Island_Lifecycle` 0x16CFE0 |
| Code | 0x167260-0x16D120, about 77 functions, all `Island_*` now, except the shared `StageProps_Count6` 0x1676B0 and `StageFx_DrawScaledTableObject` 0x168690 |
| Props | interface **0x6ED610** (`g_pfnIsland_PropInterface`): `StageProps_Count6` 0x1676B0, `Island_GetPropCollider` 0x169190, inactive test, `Island_OnPropImpact` 0x16B2E0 |
| Footsteps | `StageSurfaceSE_Island` 0x168A50 (through `GetStageSurfaceType` 0x14A4C0) |
| Stage Select | DOA2U select **row 15** (name sprite 0x50044, preview 0x5000C), singles only (section 2) |
| Reverb | rooms 0x4E / 0x98 (0x6E3128 + 0x31 * 8) |
| Flyby | 0x63FC90 + 0x31 * 8 -> list 0x63FC5C, 3 scripts (0x28, 0x29, 0x2A) |
| Stage SE row | 0x7AD248 + 0x31 * 12 = {14, 20, 20}: records 249-269 (21), emitters 475-495 (21) |
| Fog / lights | fog row 0x6C9938 (= 0x6C9318 + 0x31 * 0x20; mode 2), stage lights 0x6CD938, fighter lights 0x6D31F8, win-pose lights 0x6D4D78 + 0x31 * 0x140 (read by 0x116C30), extra fogs 0x6EDC18 / 0x6EDC38, light sets 0x6ED998 / 0x6EDAD8 |
| Areas | one. `SubStageID` is always 0. There is no transition |
| Linked stage | none: `CompanionStages` 0x695978[0x31] = 0xFF (read by 0x104780 / 0x107B60) |

**Prop interface table (correction to the guide).** The guide names 0x6E3480 as the prop
interface table. For Island, 0x6E3480 + 0x31 * 4 is 0. The interface that
`GetPropCount` 0x14A1A0, `GetPropInfo` 0x14A1D0, `IsPropInactive` 0x14A230 and
`CallPropOnImpact` 0x14A260 read is **0x6E3360 + id * 4**. Island's entry points to
0x6ED610; Koku An's points to 0x750E38 and Yozakura's to 0x74EF7C. The table at 0x6E3480
belongs to the `CountCurrentStageProps` 0x14A290 family.

### The dat: 4 sections, ground in section 1

`top = [0x10, 0x2350, 0x21F7C, 0]`. The first dword is 0x10, so the table has 4 entries
and the last one is empty.

| Section | Offset | What | Read by |
|---|---|---|---|
| 0 | 0x10 | object transforms for instancing: 3 groups (group 0, group 1, group 2 drawn through the fade system) | `BuildStageObjectMatrices` 0x2657C0 (`Island_Lifecycle` message 1, `GetStageData(slot, 0)`), 0x264AE0 (matrix) / 0x264B70 (count) |
| 1 | 0x2350 | **the ground**: `{grid +0x18, wall vertices +0x1F448, wall definitions +0x1F904, end +0x1FC2C}` | the setup function 0x141960 |
| 2 | 0x21F7C | a `PVX\0` / `0100` container: the occluders of the fade system | `FUN_002647B0(2, ...)` (fade init), occlusion test 0x2648F0 via 0x14B4D0 |

**Not section 0.** Here the ground is section 1. Yozakura and Koku An keep theirs in
section 0 (Koku An: sections 0 and 1, one per area). The converter needs to know which
section holds the ground for each stage (a per-stage `in_sec` in the `k_stage` AreaDef),
and it must copy sections 0 and 2 unchanged.

## 2. Stage Select

* **DOA2U row 15** of `g_abStageSelectRows` 0x6E22A4 (0x18 bytes each):
  * +0xD / +0xE / +0xF are the three variation ids, all 0x31;
  * +0x10 name sprite 0x44 and +0x14 preview 0x0C, in sprite set 5 (`spStgsel.xpr`):
    0x50044 / 0x5000C.
* **The table has 21 rows plus Random, not 14** (correction to the guide's table in
  section 3):
  * rows 0-20 are stages and row 21 is Random (id 0xFF);
  * row 0's first 6 bytes are also the span table read by
    `SetupSelectionIDArraySpan` 0x1354A0: span 0 = (0, 16), span 1 = (16, 5),
    span 2 = (0, 21).
* **Category: singles only.** `FUN_001357A0` (called from Stage Select's `Init` 0x1396FC
  and three other places) picks span 2 (all 21 rows) unless `IsTagBattle` is set or the
  next mode is `GAME_MODE_TEAM_BATTLE`. In those two cases it picks span 1: rows 16-20,
  stages 0x09, 0x38, 0x37, 0x33, 0x36. Row 15 is not in span 1, so DOA2U never offers
  Island for Tag or Team.
  * In DOA3, give Island a row in the singles list only (rule 8).
  * Put it in the automatic singles pools too: Arcade / Story, Survival, Time Attack,
    Watch and CPU.
* **Flyby:** list 0x63FC5C holds 3 scripts (u16: 0x28, 0x29, 0x2A). The menu's stage-scroll
  camera is `GetStageScrollCameraScript(0x31, n)` 0x35DF0.
* **The menu scroll.** `FUN_00264F70` returns 1 when the stage is the menu backdrop:
  title, main menu (unless 0x2A8960), or attract demo type 2. Two Island effects depend on
  it:
  * `Island_DrawSunStreak` 0x16A250 draws the streak on the water only in cutscenes or
    when FUN_00264F70 returns 1. It is never drawn in a fight.
  * `Island_CheckEffectCondition` 0x167C60 stops updating the lens flare (0x2775B0 on
    0x6EDDA0) under all of these conditions at once:
    * the UI is up (`Core::Ui::Data+4`, 0x6A7E0);
    * FUN_00264F70 returns 1;
    * the current camera script is the stage-scroll script 1;
    * fewer than 0x32 (50) frames of that script are left.

  The flare therefore freezes and fades out at the end of the scroll shot. Everything
  else draws as in a fight.
* For DOA3: compare with DOA2U's scroll, as the guide's rule 4 asks. Gate the streak and
  the flare the same way, using DOA3's own menu-backdrop / stage-select state.

## 3. Ground

`SetupFloorAndWalls` 0x143B10 -> **0x141960** (0xD7 bytes). It is straight-line stores
into `Ground::Data` only; there is **no OtherData** and no raised ground.

| | |
|---|---|
| Cell, height scale, ref y | 0.45, 1024, -0.22 |
| x, z | -69.3..66.15, -40.95..54.0 (**302 x 212**) |
| Walls | 0x65 = 101 (101 vertices, 101 definitions `{u16 v0, u16 v1, u16 angle, u16 type}`) |
| Pointers | dat + top[1] + sub-offsets [0] / [4] / [8] (section 1) |

The grid dumps correctly with z as the fast index (`cell[ix * 212 + iz]`). The scratch
dumper is in the island agent folder (`fm2.py`).

### Floor values (65,024 cells)

| DOA2U value | Cells | Height (world y) | Where | DOA2U behaviour | DOA3 |
|---|---|---|---|---|---|
| 0 | 5,532 | 1.06..1.85 | the dry sand of the islets | footsteps surface 10 (sand); no slip; deformable sand prints | **0** |
| 6 | 22,363 | 0.84..1.01 (all under the water line 1.1) | the shallow water ring and the channels between islets | slips (5 / 6 / 9: 0x104AE0); footsteps surface 6 (water); water for splashes, ripples, wakes (`Island_IsLowCellTypeAt` 0x168E50: 5 / 6 / 9 and ground <= 1.1); spray (`Island_IsSprayFloor`); glints spawn over it | **6** |
| 8 | 3,064 | 0.87..1.23 | the wet sand band at every shoreline | footsteps surface 0; no slip; not water (8 is not in the low-cell test); spray on | **0** (do not keep 8: DOA3 reads >= 8 as outside, guide 8.3) |
| 15 | 33,065 | 0.78..1.42 | outside: the deep sea beyond the ring, plus a 211-cell patch inside the south islet (x -9.45..6.75, z -17.55..-7.65) | outside (> 14); footsteps surface 6; glints spawn over it; spray on | **8** |

Keep DOA2U's values in `s_floor2u` for everything else that reads them: footsteps,
spray, glints and the water test. Test the slip with DOA3's 0xA9AD0, as the guide's 8.3
describes. Count a scripted fight's frames on each floor.

### Walls (101)

All wall vertices are at y 1.0, about at ground level. Island's walls are invisible
bounds, so their height plays no part (none of the types is height-checked).

| DOA2U type | Count | Where | DOA2U behaviour | DOA3 |
|---|---|---|---|---|
| 0x10 | 53 | around the two rocks in the south islet: the inner 15 patch, near (-6, -10) and (5, -14) | solid, no splat (not in `IsSplatWallType` 0x102430); skipped by query 2 (`IsWallSkippedByQuery2` 0x33BC0) | **8** |
| 0x1C | 32 | the outer boundary in the water ring (290 long) | solid, no splat; skipped by query 2 | **8** |
| 0xFE | 16 | the outer bound (384 long) | not a wall | 0xFE |

Neither 0x10 nor 0x1C is a splat, low or fall-over type in DOA2U, so both map to DOA3 8.
Through `CheckSecondaryFallOverStage`, a thrown or held fighter against them gets the
prop-impact path with no splat (section 5). `IsFullWallSplatType` 0xAB240's default
branch for the new id still has to be checked for type 8 (guide 8.4, step 4).

## 4. Effect inventory

`Island_UpdateAndDraw` 0x16CD40, each frame, in this order:
1. net stage-state pointers (offline: none);
2. `Island_UpdateStageMatrices` 0x168810;
3. `SaveActiveLights(0xE151F8)`;
4. fog row 0x6C9938 -> 0xE15030;
5. `Island_UpdateAnimTexObjects`;
6. `ProcessDeformGroundFrame(+0x84, 0xE15448)`;
7. `ProcessSnowSprayFrame`;
8. timers 0x6ED450 / 0x6ED454;
9. `Island_UpdateProps`, `Island_SyncPropStatesWithReplay`;
10. `Island_UpdateCirclingObjects`;
11. `Island_UpdateSwayObject(0xE15FB0)` x2;
12. `Island_UpdateWaveGridVertices(0x6ED890)`;
13. the water module (0x27D840(0), 0x27D840(1), 0x27CB40, 0x27FBC0, 0x27DEF0, 0x27F200; on the reset flag +0x87, 0x27C9C0 / 0x27D490);
14. glints, splashes, sprites, droplets;
15. the lens flare update (when `Island_CheckEffectCondition`);
16. the fade system `FUN_002677D0`;
17. the Bass splash SE;
18. the main draw list `FUN_00265490(0x6ECCB0)`;
19. `BuildSnowSprayMatrices`, `Island_DrawProps`, the birds;
20. the texture-phase counter 0xE150E0 (+0.701 a frame);
21. `SetExtraEffectFunc` slots 0 / 1 / 3 / 5.

Effects whose rows say "every frame" are skipped while `StageAnimFrozen` is set, as in
DOA2U.

`Island_Lifecycle` 0x16CFE0:
* message 1: `BuildStageObjectMatrices`, then scratch buffers of 0x2000, 0x23C, the spray
  pool (`FUN_0026F850`, `FUN_00265070`), `Island_SetupSlotObjectsAndRenderTex`, 0x360,
  0x2D0, 32,000, 96,000, 0x12C0, 0xE10, 0x1C20, `Island_AllocWaveGridForSlot`;
* message 3: `Island_CreateSlotExtraResource` 0x1673A0 (`CreateDeformGround`, config
  0x6EDEA0);
* messages 2 / 4: `Island_ReleaseSlotExtraResource` 0x167450.

`Island_Init` 0x16C510 hard-writes coordinates into 0x6ED080 / 0x6ED0B8 and copies prop
anchors into the fade descriptors.

Main draw list 0x6ECCB0 (`g_awIsland_DrawList`): 186 ops.

| Op | Count | What |
|---|---|---|
| 0 | 6 | opaque |
| 1 | 1 | additive opaque (object 0x8B) |
| 3 | 155 | `DrawObjectEx(.., 0x700, ..)` |
| 4 | 19 | additive, objects 0x4D-0x9C and 0x11A |
| 6 | 11 | callbacks |
| 7 | 1 | callback |

Particle list 0x6ECFD8: 9 ops.

| # | Effect | DOA2U functions / tables | When | Proposed DOA3 / host mechanism | Status |
|---|---|---|---|---|---|
| 1 | Scenery through the draw list (op 0/1/3/4/5, op 6/7 callbacks; DrawObjectEx 0x700) | shared interpreter 0x265490 on 0x6ECCB0 | fight + menu | **new shared host draw-list interpreter** (d2s): walks the list from DOA2.xbe at run time and draws through `d2s_draw_object` / `d2s_draw_stage_object`. Ops 1 / 4 are additive, op 5 two-pass. Island needs ops 0-9 | done: `d2s_fx_sfx_list_plain(0x6ECCB0)` (the shared stage-fx interpreter); island.c `fx_call` serves the op 6 / 7 callbacks |
| 2 | Instanced scenery from dat section 0 (groups 0 / 1) | `Island_DrawInstancesGroup0` 0x16ADC0 (objects 0x6EDC74[0x6EDCC8[i]]), `Island_DrawInstancesGroup1` 0x16AD30 (0x6EDC68[0x6EDC80[i]]), `BuildStageObjectMatrices` 0x2657C0, 0x264AE0 / 0x264B70 | fight + menu | island.c: matrices from the converted dat's section 0 at load; op-6 callbacks of the interpreter | done: `d2s_fx_locators_build(dat section 0)`, `inst_group(0 / 1)` |
| 3 | Occlusion / sorted fades (scenery that fades when it hides the fighters) | shared fade system: init 0x2647B0 (dat section 2), update 0x2677D0, occlusion 0x2648F0 + 0x14B4D0, sort 0x266F10, fade-list interpreter 0x2652F0 (op 8). Descriptors `g_abIsland_FadeDescs` 0x6ED068 (8 x 0x38). Passes: slot 0 `Island_DrawCallback_SortedObjectsNear` 0x1688A0 (pass 1), slot 3 (pass 0). `Island_DrawSortedObjectsPass` 0x1686E0; group 2 instances `Island_DrawInstanceFade` 0x16ACD0 (fade list 0x6EDC58) | fight | **new shared host port of the fade system** (Yozakura's own `update_fades` is stage-specific and does not fit); reads section 2 (PVX) from the dat | done: `d2s_fx_sfx_init(2, 0x6ED068, 8)` / `_update`; Island's own pass split ported (`sorted_pass`, 0x1686E0); group 2 through `d2s_fx_sfx_list(0x6EDC58)` |
| 4 | Fog switches inside the list (3 fogs) | `Island_ApplyStageFog` 0x168630 (0xE15030), `Island_ApplyFogB` 0x168650 (0x6EDC18), `Island_ApplyFogC` 0x168670 (0x6EDC38) | fight + menu | `d2s_apply_fog` at the same ops | done: `fog_stage` / `fog_at` |
| 5 | Light sets for parts of the scenery | `Island_DrawLitObjects` 0x168EC0 (op 7, `Island_ApplyLightSetA` 0x1685B0, 0x6ED998), palm set `Island_ApplyPalmLightSet` 0x1685F0 (0x6EDAD8); restore from 0xE151F8 | fight + menu | `d2s_apply_lights` around those draws | done: `lights_set(0x6ED998 / 0x6EDAD8)`, restored after |
| 6 | Texture flipbook (32 frames, 16 objects + 0x117) | `Island_InitAnimTexObjectFlags` 0x1672A0, `Island_UpdateAnimTexObjects` 0x1672F0, `g_awIsland_AnimTexObjectIds` 0x6ED2B8, `g_awIsland_AnimTexFrames` 0x6ED358, texture table 0xEAAD20 | every frame | island.c: swap the objects' texture by (counter & 31) | done: `flip_update` |
| 7 | UV-scrolled objects | `Island_DrawTexScrollObjects` 0x168C30, pairs `g_awIsland_TexScrollPairs` 0x6ED2A0 | fight + menu | island.c late pass, UV offset on the host draw | done: `scroll_draw` (`d2s_fx_uv_scroll` by deltas) |
| 8 | Sea surface: animated wave grid | `Island_UpdateWaveGridVertices` 0x169980, `Island_UpdateSineWaveGrid` 0x167EC0, `Island_ResetWaveGridVertices` 0x1698A0, built by `Island_BuildWaveGridFromMesh` 0x16AE50 / `Island_SetupWaveGridForSlot` 0x16BD00 / `Island_AllocWaveGridForSlot` 0x16CD00, desc `g_pIsland_WaveGridDesc` 0x6ED890 | every frame | island.c: the sea object's vertices rewritten on the host each frame (as d2s_deform moves vertices) | done: `grid_*`. **Correction:** the grid is the hammock cloth (object 0x109, desc 0x6EDD10, both hammocks), not the sea |
| 9 | Shoreline waves (11 groups) | `Island_DrawShorelineWaves` 0x167260 -> shared 0x281530; `Island_InitObjectGroups` 0x168AC0 from `g_abIsland_ShorelineGroups` 0x6EDDF0; phase 0xE150E0 | fight + menu | island.c late pass: port 0x281530's group draw | done: `shore_draw` (0x281530's texture transform emulated as UV deltas, `set_voff`) |
| 10 | Palm trees with sway (6) | `Island_DrawPalmTreeForFade` 0x169040 (map 0x6ED248) -> shared 0x266120 (sway table 0x7912D0..); hit shake `Island_StartPropReaction` 0x169310 | fight + menu | island.c: palm draw + sway; prop impact starts the shake | done: `palm_draw` / `palm_sway` (0x266120 `DrawSwayingPalmTree`, fronds from the static initialisers), shake from `isl_prop_impact` |
| 11 | Palm shadows drawn into a texture (256 x 256) | `Island_DrawPalmShadows` 0x16B1B0 (op 6), `Island_DrawPalmTreeForShadow` 0x167680 -> 0x267770 (0x6EDED0), shared render-to-texture 0x2665F0 with cameras `g_abIsland_PalmShadowCameras` 0x6ED4D0, target `Island_SetupSlotObjectsAndRenderTex` 0x167490 (stage data +0x26000), bound by `Island_BindRenderTexToObjects` 0x1675D0 to the 6 ground objects 0x6ED4A6 | every frame | host render target in island.c. A cheaper first step: render the shadow texture once per round (sway lost) | **left out** (section 10) |
| 12 | Coconuts (12): fall when a tree is hit, toward the nearer fighter, bounce, roll | `Island_InitPropStates` 0x169250 (0x6ED620 / 0x6ED624 / 0x6ED650), `Island_UpdateProps` 0x16C840, `Island_ReleasePropTowardFighter` 0x16B2F0, `Island_LaunchPropEntry` 0x169540 (SE 258), landing SE 259, `Island_DrawProps` 0x169380 (object 0xD8), gravity -0.006; states 0x48 each at `Island_PropStates` | fight | island.c + `d2s_prop_*` (count 6, collider, impact) | done: `coco_*` (12 states, release toward the nearer fighter within 2.5, gravity -0.006, damp 0x6EDEDC) |
| 13 | Coconut on the head (hazard) | section 5 | fight | section 5 | done: `isl_head_hit` on DOA3's head hurt sphere; DOA3's reaction comes from the gen hook (move 0x423B). Needs the k_g field |
| 14 | Circling birds (20) | `Island_InitCirclingObjects` 0x1676C0, `Island_UpdateCirclingObjects` 0x1695D0 (paths `g_abIsland_BirdPaths` 0x6ED658, objects 0x6ED6C0, 39 frames), `Island_UpdateAndDrawCirclingObjects` 0x1678D0 | every frame | island.c | done: `birds_*` |
| 15 | Two swaying object chains (hanging scenery; identify by eye) | `Island_UpdateSwayObject` 0x167CC0 on 0xE15FB0 x2, `Island_InitPathAnimStates` 0x169700, draw `Island_DrawObjectChain` 0x169780 / `Island_DrawMatchingObjectChains` 0x16BC90, `Island_ComputeAnchorPoints` 0x1690D0 | every frame | island.c | done: the two hammocks (`chain_*`, 0xE15FB0 / 0xE16020) |
| 16 | Sun glints on the water (pool 2000) | `Island_InitSunGlints` 0x16BF20, `Island_SpawnSunGlints` 0x169B20 (DOA2U floor 6 / 15, outside circles 0x6ED260), `Island_UpdateSunGlints` 0x169F30 (sun 0x6ED710), `Island_DrawSunGlints` 0x16A390 (point sprites, params 0x6ED950, + object +0x530 via DrawObjectsComplex; SRC_ALPHA / ONE) | every frame | island.c: `d2s_points_*` and `d2s_draw_object` | done: `glint_*` (circles {x, y, z, r} x 2 at 0x6ED254) |
| 17 | Sun streak on the water | `Island_DrawSunStreak` 0x16A250 (object +0x52C, SRC_ALPHA / ONE) | **menu backdrop / cutscene only** | island.c, same gate | **left out**: menu backdrop / cutscene only (section 10) |
| 18 | Lens flare | shared 0x276910 (init) / 0x2775B0 (update, 0x6EDDA0) / 0x276EE0 (draw, 0x6ED720 + 0x6EDDA0) via slot 5 `Island_DrawCallback_FogEffect` 0x1689F0; gate `Island_CheckEffectCondition` 0x167C60 | fight + menu | **new shared host lens flare** (or DOA3's own, if one fits) | done: `d2s_fx_flare_*` (suns 0x6EDDA0, elements 0x6ED720); drawn in `isl_late` (needs the k_g field) |
| 19 | Fighter splashes: rings (pool 100, object 0x163) | `Island_SpawnFighterSplashes` 0x16BFA0 (bones 0x6ED988 crossing y 1.1 over water), `Island_SpawnAdditiveParticles` 0x16A560, `Island_UpdateAdditiveParticles` 0x16C360, `Island_DrawAdditiveParticles` 0x1680A0 | fight | island.c on DOA3's bone positions | done: `rings_*` / `splash_spawn` (ring max from DOA3's rings 0x9BB908) |
| 20 | Fighter splashes: droplets (pool 200) | `Island_InitBallisticParticles` 0x168270, `Island_SpawnBallisticParticles` 0x16AA30, `Island_UpdateBallisticParticles` 0x1682F0, `Island_DrawBallisticParticles` 0x1683E0 (points + objects 0x6ED990) | fight | island.c `d2s_points_*` | done: `drops_*` |
| 21 | Second additive sprite set | `Island_UpdateAdditiveSprites2` 0x16A890, `Island_DrawAdditiveSprites2` 0x168190 | fight | island.c | **left out**: nothing in DOA2.xbe spawns them (section 10) |
| 22 | Water module: ripple rings | shared 0x27CB40 / draw 0x27CC10 (Island case: `StageFx_DrawScaledTableObject` 0x168690, table `g_awIsland_RippleObjects` 0x6ED274); slot 1 `Island_DrawCallback_LightsFog` 0x168900 | fight | **new shared host water module** (d2s_water.c) | done: `d2s_fx_water_*` (DOA3's own water module) with Island's callbacks |
| 23 | Water module: wakes, bone height history, splash pools | shared 0x27DEF0, 0x27D840 (x2), 0x27F200 / 0x27FBC0 / draw 0x27F150 (**EFC objects 73 / 75** = 0xEB32C4 / 0xEB32CC from DOA2U's `efc0.xpr`); resets 0x27C9C0 / 0x27D490 / 0x27D7E0 / 0x27FCD0 / 0x27EE10; callbacks 0xE650A4 = `Island_GetWaterHeight` 0x167390 (1.1), 0xE650F0 = `Island_IsLowCellTypeAt` 0x168E50 | fight | d2s_water.c. The EFC objects need DOA2U's `efc0.xpr` (datahdd.afs 3, 724,992 bytes) or DOA3 stand-ins | done: as row 22; the callbacks `isl_water_height` (1.1) / `isl_low_cell` go through `d2s_guest_fn_f` / `_i` |
| 24 | Water spray kicked up in the shallows | shared spray 0x26F290-0x271E00, `CreateSnowSprayPool` 0x2717A0 **mode 1**, config `g_abIsland_SprayConfig` 0x6ED3F4, floor callback `Island_IsSprayFloor` 0x169010 (5 / 6 / 8 / 9 / 15), growth 1.02, block table **0x7AE140** (Koku An: 0x7AE030); draw 0x26F720 in slot 3; `BuildSnowSprayMatrices` | fight | generalise kokuan.c's spray_* into d2s (mode, config, block table, floor test as parameters) | done: a local mode-1 copy of kokuan.c's spray, marked `TODO d2s_fx: move to shared` |
| 25 | Footprints in the sand | `CreateDeformGround` 0x272FB0 via `Island_CreateSlotExtraResource` 0x1673A0, config `g_abIsland_DeformConfig` 0x6EDEA0; `ProcessDeformGroundFrame` 0x273CB0; `StartDeformGroundRound` 0x273C40 | fight | `d2s_deform_setup(0x6EDEA0)` / `_reset` / `_update` (d2s_deform.c already names Island) | done: `d2s_deform_setup(0x6EDEA0)` / `_reset` / `_update` |
| 26 | Fighter shadow offset 0.15 (on sand) | 0x62920 (Island with White Storm upper and Miyama winter) | fight | DOA3's shadow y + 0.15 for the stage (as Koku An's snow) | **core** (section 11) |
| 27 | Fog, stage lights, fighter lights, win-pose lights | 0x6C9938, 0x6CD938, 0x6D31F8, 0x6D4D78 + 0x31 * 0x140 (0x116C30); fog for the post-battle sequence 0x118C90 | always | `k_g` GuestStage rows as for Koku An | core: the k_g row (fog NULL: its table's) |
| 28 | Stage SEs and ambience | records 249-269 / emitters 475-495 (op 16 / 18 / 19 surround conditions in the scripts); 258 / 259 coconut launch / land (emitters 481 / 482); 266 the Bass throw splash (emitter 492); StopStageSE 0x1E1 / 0x1E2 in replays; bank env_BC.wva | always | d2s SE interpreter. **Over the core's limits:** SE_RECS 8 / SE_EMS 12 and SE_BANK_MAX 0x36000 (see below) | core SE interpreter; coconut SEs in island.c |
| 29 | Footsteps | `StageSurfaceSE_Island` 0x168A50 -> 0x14B400: 5 / 6 / 9 / 15 -> surface 6 (water), 8 -> 0, else 10 (sand) | fight | `k_g` surface hook on `s_floor2u`; the water and sand footstep waves in the bank | done: `isl_surface` (5 / 6 / 9 / 15 -> 6, 8 -> 0, else 10) |
| 30 | Bass's throw into the water: splash SE + effect | shared `FUN_0026AF80` (Bass move 0x177 THROWING, water by 0x14C0B0) -> `FUN_00266850(0x10A)` / `FUN_002668E0(0x10A, bones)` | fight | DOA3's Bass: the same test on DOA3's move id for that throw, then SE record 266 | **left out** (section 10) |
| 31 | Reverb | rooms 0x4E / 0x98 | always | `k_g` rooms | core |
| 32 | Reflections | none found: no mirror pass in the lists or the callbacks | - | - | - |
| 33 | Transparencies per material (rule 9) | additive ops 1 / 4 in the list; SRC_ALPHA / ONE for glints and streak (SetBlendFunc(0x302, 1)); alpha test and z write are per material in the xpr | always | read each material's states from stage_BC.xpr when drawing; check by eye against DOA2U | done: `d2s_fx_render_flags` / additive ops; check by eye |
| 34 | Net stage-state sync | `Net_ShouldSendStageState` / `Net_ShouldApplyStageState` | online | not needed (online off) | - |

## 5. Interaction rules and danger zones

These come from a survey of every DOA2U function that reads the current stage id
(0x87CFA4); the 196 functions are in the scratch file `survey_dec.txt`. Then a grep for
`STAGE_ID_ISLAND`.

| Rule | DOA2U | DOA3 counterpart | Plan |
|---|---|---|---|
| Boundaries / fall edges / move-dependent boundary sets | `QueryStageBoundaryAndDangerWalls` 0x105380: **no Island case** | 0xAA8C0 | none: `d2s_move_bounds` returns 0 for Island; no fall edges |
| Secondary fall-over group (a thrown or held fighter against a wall: prop impact, no splat) | `CheckSecondaryFallOverStage` 0x101C00 includes 0x31 | DOA3 group 0x37 / 0x40 / 0x43 / 0x4C via gen hand edits | already done: `d2s_secondary` returns 1 for 0x31 |
| **Coconut on the head** | `UpdateHitStates` 0x116030 calls `FUN_0014A490(f)` for each fighter (gated by the Fighter +0x42 byte at 0x87AF06 / 0x87AE72). For Island it calls `Island_TryLaunchPropForFighter` 0x16BC10: an idle coconut assigned to this fighter within 0.25 of the fighter's head hurt sphere (`FUN_00264F30`: the first hurt collider of type {1, 1}) bounces off (`Island_LaunchPropEntry`, SE 258) and the fighter gets common move **0x20C** through `FUN_0010EAB0` (CurrentState from 0x10C3B0, 0xDF3A20[f] = 6). Crimson Lower has the same hook (`FUN_001C1050`) | DOA3 has no such rule. DOA3's move for DOA2U common move 0x20C is **not found** yet | a d2s hook at DOA3's counterpart of the 0x116030 call site (`d2s_head_hit(f)`), and a DOA3 common reaction move with the same animation (find it by DOA2U 0x20C's motion). Shared with a Crimson Lower port |
| Slippery floors | 0x104AE0 via 0x14B400: 5 / 6 / 9 | 0xA9AD0: material 6 | converter: 6 -> DOA3 6 |
| Outside floor | > 14 | material bit 3 (8) | 15 -> 8 |
| Water height and water throws | `FUN_0014C0B0` (Island in the case group that returns the water height; 1.1 for Island, from `Island_GetWaterHeight`) is read by `FUN_0010C1F0` (from `StartThrowWallChecks` 0x10CA94) and `FUN_0026AF80`. 0x10C1F0 swaps a throw for its water version when the landing point is water at least 0.05 deep (table 0x441B38, 2 rows: fighter 0x18 move 0x157 -> 0x15B, fighter 0x08 move 0x125 -> 0x129) | none known | check whether DOA3's movesets have these water variants; if so, the same test with DOA3's ids; otherwise leave it out (note it) |
| Bass throw splash | `FUN_0026AF80` | none | row 30 above |
| Footstep surface | `GetStageSurfaceType` 0x14A4C0 -> `StageSurfaceSE_Island` | `d2s_footstep` | row 29 |
| Shadow offset | 0x62920 (+0.15) | DOA3 shadow code | row 26 |
| Floor-5 throw rule | `FUN_00104780` (CompanionStages < 0 and floor 5, then `ReturnZero`): dead code | - | none |
| Tengu whirlwind blend | 0x64170 (Island case) | Tengu is not in DOA3 | none |
| Per-stage fog / win lights by id range | 0x116C30 / 0x118C90 (ids under the bound read 0x6D4D78 / 0x6C9318 rows) | GuestStage rows | row 27 |

There are no damage floors and no damage walls on Island.

## 6. Replays

DOA3's KO replay plays recorded frames (it does not re-run the fight), so host state has to
come from the records (STAGE_IMPORT_GUIDE.md rule 10, STAGE_SELECTION_AND_REPLAY.md
section 5). Until 2026-12-22 the core never saved a record for an imported stage (its save
was hooked on Lorelei's own writer 0x104090), so `isl_replay` had never run.

**DOA2U (Ghidra, DOA2.xbe):**

* `Island_SyncPropStatesWithReplay` 0x16B530, called by `Island_UpdateAndDraw` after
  `Island_UpdateProps`. Live (INTRO / FIGHT / KO / OVER 1-3) it packs each coconut's
  {attached +0x0E, landed +0x11, launched +0x10} (`Island_PropStates` + i * 0x48), 3 bits,
  five to a u16, into `ReplayDataPtr` +0x54, and the last moving coconut's index / place
  into +0x44 / +0x48..+0x50. In REPLAY (and OVER 4) it unpacks the played record
  (`DAT_008a7edc`). A moving coconut, whichever it is, goes to the record's place,
  interpolated to the next record (`DAT_008a7c98`) by the play position's fraction. A
  landed one goes to its own +0x38 (the place of its last update, so where it lay at the
  KO: a coconut falls once a round). It plays SE 0x102 when launched turns on and 0x103 when
  landed turns on, but not while the replay runs backwards (`DAT_008a7ed4`) or has jumped
  (`DAT_008a7be1`). It stops 0x1E1 / 0x1E2 when they turn off.
* `Island_UpdateProps` 0x16C840 does not run in replays (no falls, no palm-hit release, no
  head launch).
* The replay's start: `ResetStageFrameFlags` 0x14C280 raises StageWork +0x87. Island's
  frame then resets only the water module (FUN_0027c9c0 / FUN_0027d490), the splash rings
  (`Island_UpdateAdditiveParticles` 0x16C360) and the droplets
  (`Island_UpdateBallisticParticles` 0x1682F0). **`Island_Init` does not run**:
  `StageWorkReset` runs on ResetStageData only. Footprints, palms, birds, hammocks, the
  coconuts and the spray carry on from the KO. Island does not call `ClearSnowSprayPool`,
  unlike White Storm upper, Koku An and Miyama winter.
* `Island_UpdateCirclingObjects` 0x1695D0 has its own replay path. It steps by
  `GetStageTimeStep` 0x14B2A0: the frame and the bob by whole steps, the angle by the step.
* Spray: `EmitFighterSnowSpray` 0x270040 emits in replays from the replayed bones. While
  the replay runs backwards it only counts its timers down.

**Here (island.c, 2026-12-22):**

* `isl_replay(b, 0)`: the record (32 bytes): bytes 0-4 the 36 bits (coconut i at bit 3i:
  attached 1, landed 2, launched 4); 5 = 1 (written); 6 / 7 the moving coconuts A
  (DOA2U's, the last in index order) / B (0xFF none); 8-19 A's place (floats); 20-25 A's
  velocity (s16 / 8192); 26-31 B's place (s16 / 256; Island lies within x -69..67,
  z -41..54).
* `isl_replay(b, 1)` (logic, after ReplayPlayFrame) only keeps the bytes.
  `coco_replay_apply` gives them back at each replay draw, after the replay start's reset.
  The first record reaches the logic before that reset's draw. The apply is idempotent, so
  a record played on two frames (the 0.5 -> 1 ramp) changes nothing the second time.
  * A moving coconut: A at its place + velocity * DOA3's fraction 0x5CD23C (DOA2U's
    interpolation: the record's velocity is the one its next update moves it by), never
    below the ground. B at its own place. Any third coconut takes A's place, as in DOA2U.
  * A landed coconut: at `prev`, its landing place from the fight.
  * If a coconut has no fall in this host round (`fell` is 0), it goes under its place on
    the palm, on the ground.
  * SE 0x102 / 0x103 on the bits' rising edges, not on the first apply, not backwards
    (`d2s_time_step() < 0`), not after a jump (0x5CD235). `d2s_se_trigger` is silent in
    replays (section 11).
* The replay's start (`d2s_take_reset` while `d2s_replay()`): `replay_reset`, not
  `round_init`. It clears the water (`d2s_fx_water_reset`), the rings, the droplets and the
  splash bone history, as DOA2U. It also clears the sand spray and its bone history, which
  DOA2U's Island does not do: under rule 10 the fight's last spray does not belong in the
  replay's first frame. Coconuts, footprints, palms, birds, hammocks, glints and fades
  carry on, as in DOA2U.
* Spray in the replay: `spray_triggers` runs on forward replay frames too. Backwards it
  emits nothing and drops the bone history, so a rewound step is not read as a move.
* Birds: the replay path of 0x1695D0, by `d2s_time_step()`.
* Not changed: palm-hit shakes (`isl_prop_impact`, live fights only), `coco_update` (live
  fights only), the head hit (the core's `d2s_head_hit` is 0 in replays). Nothing writes
  guest fighter state.

## 7. Risks, open questions, plan

### Risks and open questions

1. **Ambience bank 563,080 bytes against `SE_BANK_MAX` 0x36000 (221,184).** The stage SE
   buffers are DOA3's (table 0x2D3E80[4] / [5] = 0x946320 / 0x97C320, read at
   loc_000852F1 in recomp_0002.c). A bigger host-owned buffer is needed: repoint the two
   entries.
   * Alternatively, a DOA3-side trim of the long stereo loop (wave 5, 167 KB), but that
     changes the sound.
   * This blocks the sound step, not the rest.
2. **21 SE records / 21 emitters against `SE_RECS 8` / `SE_EMS 12`** (d2s.c line 1450):
   raise both (to at least 24).
3. **Move 0x20C** (the coconut stagger) has no known DOA3 counterpart. Until one is
   found, the coconut can bounce and play its SE without a reaction.
4. **Shared engine modules not yet ported:**
   * the draw-list interpreter, the fade / occluder system with the PVX section, the
     water module, the lens flare, render-to-texture shadows and the shoreline group
     drawer;
   * each is a few hundred lines of host code, and all of them can be reused by later
     water stages (Aerial Gardens, Crimson, Miyama, Safari and Burai Zenin share
     0x14C0B0's water group).
5. **EFC objects 73 / 75** (splash pools) come from DOA2U's effect xpr `efc0.xpr`
   (datahdd.afs entry 3, file id 3, registered into 0xEA6838 by 0xD35xx; pointers
   0xEB31A0; `GetPartObject` 0x4E4F0 treats 0x2000 | idx as EFC). The core loads it now
   (2026-12-20): `d2s_efc_obj(idx)` in d2s.c gives the registered object.
6. **Double splashes.** Check whether DOA3 draws its own splash / footstep effects on
   material 6. Island's splashes (rows 19-23) would then double them.
7. **The DOA3 id.** It is to be assigned by the coordinator from 0x4E-0x5D (0x57 and 0x58
   are taken). `IsFullWallSplatType`'s default branch for type 8 at that id must be
   checked.
8. **Floor 8 (shore).** It maps to DOA3 0, which also gives it DOA3's normal footstep
   effects. This is the right call for behaviour. Check by eye that nothing in DOA3 treats
   it as sand.
9. **The two "object chains"** (row 15) have not been identified visually.
10. The grid is read with z as the fast index. Confirm that the converter's reader agrees
    for this stage; Koku An's and Yozakura's grids use the same layout.

### Implementation plan (ordered)

1. **Shared core:**
   * `k_stage`: a per-stage ground section index (`in_sec` = 1 for Island). The other
     sections are copied as they are. Island is Data-only, with no OtherData.
   * `D2S_COUNT` 2 -> 3, or more if the other new stages land at the same time.
   * `SE_RECS` / `SE_EMS` up to at least 24.
   * The stage SE buffer: a host buffer of at least 0x8A000 (565 KB), with
     0x2D3E80[4] / [5] repointed to it.
2. **Identity:**
   * the DOA3 id and file row, the T: names (`stage_BC.xpr`, `sBC_dat.bin`, `env_BC.wva`);
   * the `k_g` row: rooms 0x4E / 0x98, fog 0x6C9938, lights 0x6CD938, fighter lights
     0x6D31F8, flyby 0x63FC5C x3;
   * the singles Stage Select row with sprites 0x50044 / 0x5000C, and the automatic
     singles pools.
3. **Ground:**
   * floor 0 -> 0, 6 -> 6, 8 -> 0, 15 -> 8; walls 0x10 / 0x1C -> 8, with `s_floor2u`
     kept;
   * a scripted fight that counts slip frames on the water and checks the rocks block.
4. **Draw:**
   * the shared draw-list interpreter, then Island's list 0x6ECCB0 with its callbacks:
     fogs, light sets, instances (dat section 0);
   * then the fade system (section 2);
   * this gives the static stage.
5. **Animated scenery:** the flipbook, UV scroll, sea wave grid, shoreline waves, palm
   trees with sway, birds and object chains.
6. **Sound:** the bank, footsteps (DOA2U surfaces 6 / 10 / 0), the coconut SEs, Bass's
   splash.
7. **Props:** 6 palm colliders, the shake, 12 coconuts; then the head hit once move 0x20C
   is mapped.
8. **Water:**
   * `d2s_deform_setup(0x6EDEA0)` for the sand;
   * spray mode 1, generalised out of kokuan.c;
   * the water module (ripples, wakes, splash pools, with the EFC decision);
   * Island's own splash rings, droplets and sprites.
9. **Light effects:** sun glints, the lens flare, the sun streak (menu / cutscene gate),
   and the palm shadows. The shadows first as a static texture per round, then live.
10. **Menu scroll check, replay check, the checklist** (guide 20).

### Effort estimate

There is no tier, transition, fall or break work, so the interaction side is small (the
head hit only). The effect side is the biggest of the three ports so far: 31 effect rows,
five new shared engine modules (draw-list interpreter, fade system, water module, lens
flare, render-to-texture), a sound-bank size change and an EFC dependency.

| Part | Estimate |
|---|---|
| Steps 1-4 (static, playable stage) | about what Yozakura's first playable build took |
| Steps 5-10 | about 1.5x Koku An's effect work |

The shared modules make the next water stages cheaper.

## 8. Shared-function notes for the coordinator

* **Prop interface table:** the guide (and the brief) say 0x6E3480. The table that
  `GetPropCount` 0x14A1A0, `GetPropInfo` 0x14A1D0, `IsPropInactive` 0x14A230 and
  `CallPropOnImpact` 0x14A260 read is **0x6E3360 + id * 4**. 0x6E3480 belongs to
  `CountCurrentStageProps` 0x14A290.
* **Stage Select rows:** `g_abStageSelectRows` 0x6E22A4 has **21 stage rows + Random
  (row 21)**, not 14.
  * Each row has 3 variation ids at +0xD..+0xF (`GetStageIDFromEntrySolo` 0x135510 reads
    +0xD + variation).
  * Row 0's first 6 bytes double as the span table `{start, count}` x 3:
    (0, 16), (16, 5), (0, 21).
  * `FUN_001357A0` picks span 2 for singles and span 1 (rows 16-20: 0x09, 0x38, 0x37,
    0x33, 0x36) for Tag and Team Battle. **This is where DOA2U decides every stage's
    category.**
* **0x14A490** (`UpdateHitStates` 0x116030, both fighters): a per-stage head-hit hook
  for Crimson Lower (0x1C1050) and Island (0x16BC10). On a hit, `FUN_0010EAB0` gives the
  fighter common move 0x20C. A d2s hook there would serve both stages.
* **0x14C0B0** (stage water height when the surface is 6): the case group is Aerial
  Gardens (night top, day upper, day lower, night lower), Island, Crimson Top, the
  Miyamas, Burai Zenin, 0x1B and Safari.
  * Its readers are the water-throw swap `FUN_0010C1F0` (table 0x441B38) and Bass's
    splash `FUN_0026AF80`.
  * One shared host port covers every water stage.
* **The water module 0x27Cxxx-0x27Fxxx** takes per-stage callbacks at 0xE650A4 (water
  height) and 0xE650F0 (low-cell test). A shared d2s_water.c with those two as stage
  hooks fits.
* **CreateSnowSprayPool 0x2717A0** has a mode argument:
  * Koku An uses mode 0 with blocks 0x7AE030;
  * Island uses mode 1 with blocks 0x7AE140, growth 1.02, and its own floor callback;
  * kokuan.c's spray_* code should take these as parameters.
* **`FUN_00264F70`** = "the stage is the menu backdrop" (title, main menu, attract type 2).
  Stage effects use it to draw menu-only effects.
* **`d2s_deform.c`** already names Island; its config is 0x6EDEA0. Island creates it on
  Lifecycle message 3, not in a load hook.
* **Dat layout:** the ground is not always section 0. Island's is section 1, and sections
  0 (instances) and 2 (PVX occluders) belong to the engine's instancing and fade systems.
* **SE limits:** Island needs 21 records / 21 emitters. Its bank (563 KB) is over
  `SE_BANK_MAX` 0x36000, so the stage SE buffer table 0x2D3E80[4] / [5] needs a host
  buffer.
* **Generic per-stage rows** read by id with a bound (`LoadedStageSlots <
  (STAGE_ID_MIYAMA_FALL | STAGE_ID_07)`): win-pose lights 0x6D4D78 + id * 0x140
  (0x116C30) and fog 0x6C9318 + id * 0x20 (0x118C90).
* Ghidra (DOA2.xbe):
  * 18 functions renamed (0x167260 ... 0x16B1B0) and plate comments written;
  * every `Island_*` plate now ends with a `doa3-recomp:` line;
  * 29 Island tables labelled (`g_..Island_..`, 0x6ECCB0-0x6EDED0);
  * no shared plate was changed.
  * 2026-12-08 (port pass): `FUN_00266120` -> `DrawSwayingPalmTree`, `FUN_002665F0` ->
    `RenderPalmShadowTexture`, `FUN_0026AF80` -> `Island_SpawnBassWaterSplash`; 60 plates
    now end with `doa3-recomp: island.c <host function>`.

## 9. Implementation (island.c)

Everything is read at run time from DOA2.xbe (`doa2u_xbe_*`) and the converted xpr / dat.
No DOA2U data is pasted into the source.

* **Static initialisers.** The palms, fronds, coconut places and hammocks are built by
  DOA2.xbe's static initialisers in [0x3414A0, 0x342B25). They write the BSS
  0xE14000-0xE17000. `sinit_run` emulates that x86 subset into a host shadow (`s_bss`).
  The calls it handles: 0x283E50 identity, 0x283FC0 translate, 0x283D30 scale, 0x285570 /
  0x285450 / 0x285330 rotations in radians, 0x283ED0 copy. Records: palms 0xE15450 +
  i * 0x90; fronds 0xE15BF0 / 0xE157B0 / 0xE160A0 (0x50 each); coconut groups 0xE16460 /
  0xE15B70; hammocks 0xE15FB0 / 0xE16020 (0x70 each).
* **Spaces.** DOA2U fighter space is DOA3 world space. `s_stage` = world, then translate
  (0, 1, 0) (0xE15100). The billboard `s_bb` = RotY(yaw), then RotX(-pitch) (0xE14FF0).
* **Fades.** `d2s_fx_sfx_init(2, 0x6ED068, 8, ...)`. The sort points of entries 0 / 1 are
  read from the MOV immediates in `Island_Init`'s code. The palm entries (map 0x6ED248)
  take the palms' translations.
* **Collider (`isl_props`).** It uses the DOA3 format filled with DOA2U's data: radius
  0.3, height 7. Type-1 palms lean along palm rotation x (0, 4.730012, 1.64).
* **Head hit.** The fall reaches the fighter's DOA3 hurt sphere of type {1, 1} (types
  0x5A2818, positions 0x598C80), radius 0.3. That is DOA3's reach; DOA2U's 0.25 is not
  used.
* **Replay (`isl_replay`, `coco_replay_apply`, `replay_reset`).** See section 6: the
  coconuts come from each record (12 x 3 bits, two moving coconuts, A interpolated). The
  replay's start clears what DOA2U's +0x87 clears, plus the spray.
* **Determinism.** All random numbers come from `d2s_fx_rand`. Every pool is reset in
  `round_init` (Init on each round and on `d2s_take_reset`).
* **Test log** (`d2s_test()`): load / round lines, then a status line every 600 frames.
  It also logs "draw list: callback 0x... not ported" for any callback it does not serve.

## 10. Left out, and why

| Effect | Why |
|---|---|
| Palm shadows into a 256 x 256 texture (`Island_DrawPalmShadows` 0x16B1B0, `RenderPalmShadowTexture` 0x2665F0; ground objects 0xDE-0xE3) | Needs a host render-to-texture path that the core does not have. The callback is skipped and the six shadow objects are not drawn, so nothing wrong is drawn. Candidate for a shared `d2s_fx` render-target engine |
| Sun streak (`Island_DrawSunStreak` 0x16A250) | Gated by `FUN_00264F70`: menu backdrop / cutscene only. The fight never draws it |
| Second additive sprite set (0x16A890 / 0x168190) | No code in DOA2.xbe spawns into its pool, so it is dead in DOA2U too |
| Bass's throw splash (`Island_SpawnBassWaterSplash` 0x26AF80) | Tests DOA2U move 0x177. There is no DOA3 move mapping for that throw |
| Bird SE point 0xE153AC | Written only, never read (dead in DOA2U) |
| Shadow offset +0.15 (0x62920) | DOA3's shadow code, a core hook (section 11) |
| Water-throw swaps (0x10C1F0, table 0x441B38) | Gameplay; DOA3's rule applies |
| Net stage-state | Online off |
| The replay's clock on the palms, texture frames, scrolls, shore, hammocks, cloth, glints, rings, droplets and spray motion (DOA2U steps them by `g_flStageFrameStep`, the replay's step, and some backwards) | Ambient, not fight state (rule 10). They run one step a drawn frame in the replay too. The birds do follow the replay's step (section 6) |
| Replay SEs 0x102 / 0x103 and the stops 0x1E1 / 0x1E2 | The core keeps stage SEs silent in replays (section 11, item 2) |
| Coconuts in reels of older fights (DOA3 0x83A20 / 0x83600) | The apply runs only in the KO replay (`d2s_replay()`). A landed coconut with no fall this round is put under its palm place |

## 11. Core changes needed (not in island.c)

1. **d2s.c `k_g` row 0x17**: done (bank 59, `&isl_props`, `isl_late`, `isl_head_hit`,
   `isl_replay` are in the row).
2. **Stage SEs in the replay**: DOA2U's sync plays 0x102 / 0x103 when a played record turns
   a coconut launched or landed, and stops 0x1E1 / 0x1E2. `d2s_se_trigger` and
   `d2s_se_fade_stop` do nothing in replays, so the replay's coconuts are silent.
   `replay_se` in island.c is where the call goes. It needs a core call that plays a
   stage SE record during the replay, such as `d2s_se_trigger_replay(rec, pos)`, given only
   on the forward edges island.c already detects.
3. Optional: the fighter shadow +0.15 on Island (DOA2U 0x62920), as for Koku An's snow.
4. Later: a shared render-to-texture engine for the palm shadows; moving the mode-1 spray
   into `d2s_fx` (both copies are marked).

## 12. Hand-test checklist

Build state (2026-12-08): island.c compiles on its own (MSBuild ClCompile). The full
build was blocked by an error in another stage's file (dangerzone.c `s_explo_t`), so
nothing below has been checked yet.

Run with `DOA3_SINGLE_WINDOW=0`, `Logging=1`; autopilot: `DOA3_YOZAKURA_STORY=1
DOA3_AUTOPAD=1 DOA3_YOZTEST_STAGE=54`. By hand: Island2U dip switch, singles Stage Select.

- [ ] Log: the load line shows locator counts > 0, and there are no "draw list: callback
      0x... not ported" lines.
- [ ] Static stage: sand islets, sea, rocks, huts, all instanced scenery; no missing or
      black objects; fog the same as DOA2U.
- [ ] Fades: the near scenery between camera and fighters fades; palms fade.
- [ ] Palms sway (6 trees, fronds move); a fighter thrown into a palm shakes it.
- [ ] Coconut falls after a palm hit, toward the nearer fighter, bounces and rolls; launch
      and landing SEs. A coconut on the head gives DOA3's head reaction (needs section 11).
- [ ] Hammocks sway and the cloth ripples (both).
- [ ] 20 birds circle; the texture flipbook and UV-scrolled water run; shoreline waves
      move along every islet.
- [ ] Sun glints sparkle on the water (not on sand, not in the two circles); lens flare
      when the camera faces the sun, hidden behind the fighters / palms.
- [ ] Wading: splash rings at the knees / feet, droplets; DOA3 water ripples and wakes.
- [ ] Sand: footprints (deform) and sand spray on running; no spray on water.
- [ ] Footsteps: water sounds in the shallows, sand on the islets; slipping on water.
- [ ] Replay (section 6): knock a fighter into a palm a few seconds before the KO. In the
      replay the coconut hangs on the palm until the replayed hit, falls at the same frame
      and along the same path (smooth through the slow start), and lands where it landed
      in the fight. Coconuts that fell before the replay window lie where they fell from the
      first frame. Rewinding puts a fallen coconut back in the air or on the palm, with no
      SEs. The log shows "the KO replay starts: water, splashes and spray cleared" and a
      "replay record: coconuts ..." line when the bits change. No splash or spray left over
      from the KO in the first frame. Spray and splashes come from the replayed steps. Birds
      slow with the replay. The next round has every coconut back on the palms.
- [ ] Second round: every pool reset (coconuts back on the trees, no stale splashes).
- [ ] Compare by eye against DOA2U on the same camera (screenshots).

## Offscreen buffers and bloom (2026-12-23)

The rule for every stage is STAGE_IMPORT_GUIDE.md section 29. On this stage:

* **Offscreen buffers** (Xbox size x Reflection resolution):
  * The sea is DOA3's own water pass (`d2s_fx_water_init`): its guest targets.
* **Bloom**: none in DOA2U.
