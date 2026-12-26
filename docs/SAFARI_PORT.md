# Safari (DOA2 Ultimate) as a DOA3 stage: port notes

Follows [STAGE_IMPORT_GUIDE.md](STAGE_IMPORT_GUIDE.md). Its shape follows
[RAYHOUSE_PORT.md](RAYHOUSE_PORT.md); [KOKUAN_PORT.md](KOKUAN_PORT.md) is the precedent
for multi-area stages. The stage is ported (2026-12-24): safari.c and safari_actors.c, and is
on Stage Select (the user, 2026-12-24).
Sections 1-8 are the research the port was written from; "Status" says what was built and
where it differs.
Every Safari-specific DOA2U function and table named here is renamed and commented in the
DOA2.xbe Ghidra project (`Safari_*`, `g_flSafari*`, `g_dwSafari*`). The plate comments
end with "doa3-recomp: <plan>". Shared functions were not touched; section 9 lists what
was found in them.

Safari is an African savanna with a river. The round starts on a small rock outcrop
(area 0, about 12.5 x 12, ground y about 1). A fighter can be knocked or thrown off the
outcrop:

* off the east edge onto a path that slopes down to the river bank (area 1);
* off the west edge, about 4 m down into the river (area 3).

From the bottom of the path, a stage-fall throw at the water's edge drops both fighters
into the river east of the outcrop (area 2). All four areas share one world frame. Herds
and single animals move round the stage on baked motion clips from a separate 2 MB file
(sSV_mot.bin). Two animals stand in the water in area 3 and are solid props. The river
surface is a simulated ripple mesh. There are splashes, a heat shimmer, a lens flare, and
camera-dependent fades.

**DOA3 has no stage at this location.** It has no savanna, no animals and no river
stage. The nearest DOA3 stage by mechanism is Lost World (DOA3 ids 0x36 / 0x40), a
jungle with a cliff drop to a lower level. It is a different place, but it uses the same
kind of tiered fall. Imported stages already borrow its prop reaction (0x11AAE0). So
everything Safari brings is new to DOA3:

* the four-level drop network;
* the herds and the moving solid animals;
* the river ripple simulation;
* the event-driven animal reactions to wall hits and prop hits.

## Status

DOA3 stage 0x5A (`D2S_SAFARI`), Stage Select row 0x1B. Code: `safari.c` (the stage, its
water, effects, falls, props, events, replay), `safari_actors.c` (the animals), `safari.h`.

| Step | State |
|---|---|
| 1 Files, names, file row, sSV_mot.bin | done. The motion file and the tail of the original stage_SV.xpr are read on the host (safari_actors.c) |
| 2 Ground, walls, floor: 4 areas, 13 dat sections | done |
| 3 Stage Select row, art, flyby; reverb; lights, fog | done; on the singles list, as DOA2U (`stage_lists`, d2s.c), and in the random picks that follow it; not in Tag |
| 4 Sound: 42 waves, 54 records, 82 emitters | done |
| 5 Stage code (section 4) | done, except the rows marked in section 4 |
| 6 Props: the post, the two hippos | done; the hippos' ovals turn with them (`d2s_prop_yaw`) |
| 7 Wall breaks | none in DOA2U |
| 8 Transitions, move boundary | done |
| 9 Replays | done (`sf_replay`: area, event, scroll, the hippos' clips and places) |
| 10 Online | off, as the other imported stages |

### Tested (2026-12-24)

In scripted runs, with the pictures and the log read:

* All four areas with the fight camera, and fixed views of each group of animals.
* Falls: 0 to 1 (branches, dust, sounds), 0 to 3 (both fall shots), 1 to 2 by Hayabusa's
  stage-fall throw at the foot of the path.
* Stage events 4, 8, 10, 15 (0xF) and 16 (0x10); the others share the same code and were
  not each seen.
* The KO replay in areas 2 and 3, the Stage Select reel (both shots), a pick from it, and
  stage changes in both directions with `DOA3_YOZTEST_STATES=1`.
* Frame time: about 2.8 ms of game work a frame.

Not tested: Tag (DOA2U does not list Safari there), and a KO replay of a fall.

### Found while building it

* **Animals with joints are skinned.** 89 of the xpr's objects have 0x24-byte vertices
  (position, weight, normal, uv; the object's +4 is 1). The converter packs them to 0x20
  with the weights after them, and the motion player skins them on the CPU for each draw.
  STAGE_IMPORT_GUIDE.md 24.1.
* **0x700 and 0x702 draw on the spot.** Queued, the near ground's soft edges blended over
  the empty background and showed black. STAGE_IMPORT_GUIDE.md 26.6d.
* **The fades during a fall** (camera state 0x1B) have their own rules by the entry's mode:
  1 fades only in a fall, 2 never in one, 3 only while the eye is not above y 1.4, 4 may
  reach 0. A fighter stunned, thrown or lying down hides nothing then. Without this the
  west cliff vanished as the second fighter stood behind its lip.
* **A prop hit comes before the wall splat's event** in DOA2U. DOA3's order is the other
  way round, so the prop hit takes over the event of the same contact.

### Not as DOA2U

* **Fall-throw sounds** play for every fighter. DOA2U leaves some out by FighterId.
* **Bass's splash** (record 0x17A) is not ported: DOA3 has no move to hang it on.
* **Win spots** (`Safari_SelectWinPosition*`, 0x14AD30) are not applied: DOA3 has no hook.
* **Stage-fall throws** use DOA3's own throws and camera (the user's rule). As in DOA2U they
  skip the path and its tumble: the pair lands in the river east (guide 23.5).
* **A knock off the east edge** gives DOA2U's stair tumble down the path (guide 23.5), then
  the other fighter jumps. The fall starts at the nearest of DOA2U's four points (0x69EED8).
* **Every round starts in area 0**, as DOA3's tiered stages do.

## 1. Identity

| | |
|---|---|
| STAGE_ID | `STAGE_ID_SAFARI` **0x34**. Four areas (SubStageID 0-3), SubStageID = TransitionID (`SetupSubStage` 0x144660). Not linked to another stage id |
| Files | `StageFileIDs` 734 / 735 = datahdd.afs partition 1 entries **196 / 197**: `stage_SV.xpr` 5,773,160 bytes, `sSV_dat.bin` 298,080 bytes |
| Animal motion file | `sSV_mot.bin` = file 736 = datahdd **198**, 2,012,752 bytes. Loaded as the "stage extra model" (table 0x693350: {0x34, fighter 0xFE, costume 0}); `LoadFighterModel` 0xD36F0 maps fighter 0xFE to 0x694000 = {0x2E0, 0xFFFF}, so the file lands in a spare fighter slot's `FighterAssetBuffers[slot][2]` (slot found by `FUN_000C5710('4', &slot)`, loaded by `FUN_000C5650` from `LoadRequiredFiles` 0xCB5D5; `FUN_000C5D40` keeps clear of that slot). With no spare slot (Tag / Team / companion stages) the actors use fallback clips at offsets into `StageDataAddresses[slot][1]` (the XPR) |
| Ambience bank | file 1390 = `env_SV.wva` (datahdd 416), 42 waves, **614,396 bytes**; wave 0 is a stereo 16 kHz loop |
| Callbacks | `StageDrawFuncTables[0x34]` (0x6E2F78 + 0x34 * 0xC) -> 0x78A418: `Safari_Init` 0x2510A0, `Safari_UpdateAndDraw` 0x251340, `Safari_Lifecycle` 0x251B40 (1 -> `Safari_HandleLoad` 0x24AF50, 2 -> `Safari_HandleUnload` 0x24B140) |
| Code | about 0x23FB00-0x251C00 (the Safari block), plus the shared modules in section 4 |
| Props | `0x6E3360[0x34]` -> `g_dwSafariPropInterface` 0x78D668 = {`StageProps_Count3` 0x22CD60, `Safari_GetPropCollider` 0x24A8F0, `Safari_IsPropDisabled` 0x245180, `Safari_OnPropImpact` 0x245290}: **3 props** (section 5.6). Note: the prop table base is **0x6E3360** (`GetPropCount` 0x14A1AE); 0x6E3480, quoted in RAYHOUSE_PORT.md, is not that table |
| Footsteps | `GetStageSurfaceType` 0x14A4C0 -> `StageSurfaceSE_Safari` 0x241B60. Area 0 always surface 5. Areas 1-3: surface 6 on DOA2U floor 5 / 6 / 9, else 5. Surface 5 steps 132, 131, 18, 15, 107-109; fall row 18, 15, 16, 17, 17, -1. Surface 6 (water) steps 134, 133, 18, 15, 110-112; fall row 18, 15, 16, 17, 17, then **85** (the splash) |
| Reverb | rooms **81 / 155** (0x6E3128 + 0x34 * 8) |
| Stage SE row | 0x7AD248 + 0x34 * 12 = {17, 23, 23}: records **336-389 (54)**, emitters **714-795 (82)** |
| Flyby | 0x63FC90 + 0x34 * 8 -> list 0x63FC6C, 1 entry. The stage's flyby flag `DAT_00E45D04` (main menu with 0x878391 == 3, `IsStageSelectFlybyRunning`, or cutscene 0x93) draws every area's lists and the larger herds |
| Start positions | default 0x693414 (Safari is not in 0x693230) |
| Win-pose spots | 0x6E4210[0x34] -> `g_flSafariWinPositions` 0x6E3840, 15 x {x, z, yaw, area}: area 0 one (0, 0), area 1 none, area 2 six, area 3 eight. Area 3 uses `Safari_SelectWinPositionArea3` 0x245950 instead (spots beside the two moving animals) |
| Lights / fog | stage lights 0x6C9BF8 + 0x34 * 0x140; fog 0x6C9318 + 0x34 * 0x20 = mode 3, colour floats (255, 140.9, 192.3, 216.5), near 293.5, far 9404.5; fighter lights 0x6CF4B8 / win-pose lights 0x6D4D78 + 0x34 * 0x140 |
| Fighter effects | `FUN_00064170` uses blend ONE for fighter effects on Safari (as on Great Wall, Suspension Bridge, Miyama spring / fall) |
| Cutscenes | 0x8D is Safari's own: `SelectCameraStateForBattlePhase` takes camera 0x1CD (via 0x2F120 / 0x2F2E0), and 0x243400 keeps the fighter stencil mask. 0x73 draws object 0x167. 0x93 is the flyby. What 0x8D shows (intro or win) was not identified |

### Reachability (modes and lists)

| Path | Safari? |
|---|---|
| DOA2U Stage Select table 0x6E22A4, row 13 (0x6E23DC): name sprite 0x50048, preview 0x50017 | spans {0, 16} (singles) and {0, 21} (all), **not** {16, 5} (Tag / Team) |
| Singles random pool 0x692BD0 | yes |
| Tag random pool 0x692BC8 = {9, 0x37, 0x38, 0x33, 0x36} | no |
| Story: `StoryModeDefs` 0x692658 (0x54 per story id, 7 fights x 12 bytes, stage at +6) | fixed in **Zack's** story (story id 0, fight 6) and **Bass's** (story id 9, fight 3); also in the story random pool 0x692BA4 (used for the 0xFF fights) |
| Survival | no (0xC7B40 fills the list with Danger Zone) |

**Areas reached per mode.** Every round starts in area 0 (TransitionID 0). The other areas
are reached only by the falls in section 5, and those happen in every mode that plays
the stage. Single fights always load sSV_mot.bin. In the Tag-type paths the stage is not
offered, so the fallback clips are seen only if something forces the stage into a
four-fighter mode.

## 2. Stage Select and the DOA3 side

* **List and pick.** As Koku An and Yozakura: one row in both of DOA3's lists, singles
  only. Do not add it to the Tag pool, as DOA2U doesn't. Story / Time Attack go through
  the relocated pool 0x303488 if the coordinator wants Safari there. DOA2U puts it in
  Zack's and Bass's stories; DOA3 has its own story lists.
* **Blocker.** A third imported singles stage meets the 16-byte variant-array blocker in
  [STAGE_SELECTION_AND_REPLAY.md](STAGE_SELECTION_AND_REPLAY.md). This is shared-core
  work.
* **Tier partner.** The tier-partner table 0x2FF818 has an out-of-range bug. Safari has no
  DOA3 tier partner, because its areas are handled as d2s areas.
* **Art.** Name sprite 0x50048 and preview 0x50017 from DOA2U's select row. The flyby is
  the single list 0x63FC6C. The flyby must draw every area and the large herds, as
  DOA2U's flag `DAT_00E45D04` does.

## 3. Ground

`SetupFloorAndWalls` 0x143B10, case 0x34, calls one setter per SubStageID. Each setter
writes `Ground::Data` only; `OtherData` walls (0xE0D64C) are 0. Each area is a top-level
dat section (as Koku An). The ground height is `/1024 + ref_y + 1.0`. The setters'
"scale" (819.2 / 512 / 1024) goes to `HeightScaleFactor` 0xE0D694, which nothing reads.

| Area | Setter | Cell | Ref y | x | z | Cells | Walls | Dat section |
|---|---|---|---|---|---|---|---|---|
| 0 outcrop | `Safari_CreateGroundArea0` 0x1428E0 | 0.25 | -0.159 | -26.75..25.25 | -26.75..24 | 0xD1 x 0xCC | 0x43 | 0 (0x40) |
| 1 path to the bank | `Safari_CreateGroundArea1` 0x1429B0 | 0.25 | -3.678 | -0.25..25.25 | -11.75..4.5 | 0x67 x 0x42 | 0x42 | 1 (0x152AC) |
| 2 river east | `Safari_CreateGroundArea2` 0x142A90 | 0.5 | -4.152 | -17.5..48.5 | -29..38.5 | 0x85 x 0x88 | 0x81 | 2 (0x18D08) |
| 3 river west | `Safari_CreateGroundArea3` 0x142B70 | 0.5 | -4.2 | -55.5..18 | -29..38.5 | 0x94 x 0x88 | 0x7C | 3 (0x22484) |

Area 1's setter stores its fields in a different order (MaxZ after CountZ).
`replay_ground` handles this, and the four setters use only `movss` / `C7 05` stores.
Each ground's sub-table is {0x18, grid, wall vertices, wall definitions} (for example
area 0: 0x18, 0x14D30, 0x15054, 0x1526C).

### Floor values (DOA2U, the cell's top 4 bits)

| Area | Value: cells, height range, extent | Meaning |
|---|---|---|
| 0 | 0: 2,051, y 0.85..1.79, x -6.5..6, z -7.5..4.75; 15: the rest | 0 = the outcrop top. 15 = outside, the drop (the danger floor DetectStageFall reads) |
| 1 | 0: 1,307, y -2.59..-0.31, x 1.5..13.75, z -7..0.25; 6: 192, x 12.75..14.75, z -7.75..1.5; 7: 2,233, x 13.25..22.5; 15: the rest | 0 = the path down. 6 / 7 = the water's edge and shallows at the foot: the trigger for the area 1 -> 2 drop (section 5) |
| 2 | 0: 1,548, x 5.5..29, z 0..22.5; 6: 419, x 12.5..22, z -11.5..2; 15: the rest | 0 = the bank. 6 = water (slippery in DOA2U; splash footsteps) |
| 3 | 0: 886, x -26..-10, z -11..19.5; 6: 843, x -20..-6.5, z -10..10; 15: the rest | 0 = the bank. 6 = water |

**Map to DOA3.** In DOA3 material 7 is a damage floor, so DOA2U 7 must not stay 7.

| DOA2U | DOA3 | Why |
|---|---|---|
| 0 | 0 | plain ground |
| 6 | 6 | DOA2U slips on 5 / 6 / 9, DOA3 on 6 |
| 7 (area 1 only) | 0 | DOA2U 7 does not slip; keep it plain |
| 15 | 15 | outside, the drop |

Footsteps and the area 1 drop trigger read DOA2U's values from `s_floor2u`
(`doa2u_stage_floor_type`), so 6 and 7 still tell apart there.

### Walls

| Area | DOA2U types (count) | Notes |
|---|---|---|
| 0 | 0x10 (11), 0x16 (13), 0x1F (24), 0x21 (8), 0xFE (11) | **0x16 = the west edge** (x about -6.5, z -6.3..4.9, zero height). **0x21 = the east edge** (x about 6, z -6.8..0.3). Both are open edges: `ClassifyWallSplatOnWallHit` 0x103E30 gives WallSplatState 3 (pass through) on 0x21 / 0x16 when the fighter's splat trigger is set (`FUN_00102DA0`), else state 2 (a plain stop). 0x1F = rocks on the north and south sides, 0.6-1.4 tall, height-checked low walls. 0x10 = no-splat rock faces |
| 1 | 0x10 (33), 0xFE (33) | 0x10 = the side faces of the path (z -7 and z 0, 3.1 down to 0.2 tall) and a 0.26 kerb at x 13.25 for z < -7 and z > 1. **The foot of the path (x about 13, z -7..0.7) has no wall**: it opens onto floor 6 / 7 |
| 2 | 0x10 (50), 0x12 (9), 0x17 (19), 0x1F (20), 0xFE (31) | 0x12 / 0x17 / 0x1F: banks and rocks, many under 1.2 m |
| 3 | 0x10 (38), 0x12 (21), 0x17 (11), 0x1F (25), 0xFE (29) | the same set |

**Map to DOA3** (as Koku An and Yozakura):

| DOA2U | DOA3 |
|---|---|
| 0x16, 0x21 | 0xE, the pass-through (Koku An's open spaces) |
| 0x10 | 8 |
| 0x12 | 10 |
| 0x17, 0x1F | CUT at 1.2: low parts 0x14, full parts 10 |
| 0xFE | kept |

No Safari wall is a fall-over type: there are no 0x14 / 0x15 / 0x26 walls. Safari is
also not in `IsStageFallOverWallAllowed` 0x101B80, `FUN_00101B10` or
`CheckSecondaryFallOverStage` 0x101C00, so DOA3's over-the-wall fall (0xC / 0xD / 0x18)
is not used. `d2s_secondary()` stays 0 for 0x34.

### The dat

There are 13 real sections; the header top is 0x40, with 16 slots and the last 3 zero.

| Section | Holds | Read by |
|---|---|---|
| 0-3 | the four grounds | SetupFloorAndWalls |
| 4-7 | surface sim #1 (0x477 nodes; count, nodes, cells, lookup): the river surface in areas 0-2 | `Safari_CreateSurfaceSims` 0x248960 via `StageDataAddresses[slot][0]` + 0x10..0x1C |
| 8 | PVX occluders | `Safari_ProcessOcclusionFades` 0x249EA0 (0x14B4D0 / 0x14B5E0) |
| 9-12 | surface sim #2 (0x677 nodes): area 3's water | the same |

Section 12 runs to the end of the file (23,652 bytes).

**The converter must keep sections 4-12.** `doa2u_stage_convert_dat` has `at[8]` and
`StageDef.out_src[8]`. That holds 4 grounds + 4 extras at most, and Safari needs 13 out
sections. Raise both, for example to 16. `D2S_AREAS` (doa2u_stage.h) is **2** and must
become 4. This touches `s_floor2u`, `s_mb` (move bounds) and every per-area array. The
dat (298,080 bytes) fits the 0x140000 slot / 1 MB region (guide section 5).

## 4. Effect inventory

Every call made by `Safari_UpdateAndDraw` 0x251340 and `Safari_Lifecycle` 0x251B40, by
effect. Fight-cutscene column: "both" = the effect runs in fights and in cutscenes or the
flyby. All are ported except E25 (online), E31 and what "Not as DOA2U" lists. The last
column is the plan they were written from. The species below were guesses from the code;
the pictures showed most of them: C28 elephants, BF8 / D18 lions, D9C vultures, B04 and
C98 flamingos (C98 flying), B70 and C14 hippos (C14 the two in area 3's water). The
giraffes, zebras and other birds are among C50, DBC and B38.

| # | Effect | DOA2U | Fight-cutscene | Proposed DOA3-host mechanism |
|---|---|---|---|---|
| E1 | Static scenery by area: area 0 36 opaque objects (0x78A428); areas 1-2 7 (0x78A470) + 0x78A480 / 0x78A484 by fade; area 3 11 (0x78A488) + 3 (0x78A4A0) while fade 0x78D2FC < 1; `DrawObjectIfVisible` sets 0x78A4A8 / 0x78A4B4 (area 0, frame counter 0xE45D2C < 1000), 0x78A4BC / 0x78A4C0; alpha-cut lists 0x78A4C4 / 0x78A4DC (`FUN_00288C00`, 0x702); objects 0x169, 0x181, 0x10E, 0x11F-0x121 (0x700), 0x171 (0x400); 0x14E / 0x14D under the fighter stencil mask; 0x167 in cutscene 0x73. The flyby draws all lists | `Safari_UpdateAndDraw`, 0x243400 (draw lists, stencil) | both | safari.c draws the per-area lists through the host's DrawObject path, keyed on `d2s_area` |
| E2 | Render flags and table copies at load: 0x78A508 (14), 0x171, 0x143, 0x144, 0x157-0x15B, 0x13B / 0x13C; `FUN_00286590` on 0x13B / 0x13C; `FUN_002863E0`(object 0x100, 10.0) | `Safari_HandleLoad` 0x24AF50 | both | port 1:1 (rule 9) |
| E3 | Scrolling river texture: objects 0x13B / 0x13C, texture matrix m32 = counter * -0.0001 / -0.0002, run backwards on replay rewind (0x8A7ED4) | `Safari_DrawScrollingWater` 0x23FB00 | both | host UV scroll on the two objects |
| E4 | River ripple surface sim #1 (areas 0-2) and #2 (area 3): noise, random drops (rate by camera in the flyby), waves, normals into objects 0x14B / 0x14C; runs only when frame time > 59.3 | `Safari_ProcessSurfaceSimNoise` 0x240390, `_Drops` 0x240450, `_Waves` 0x240600, `Safari_ApplySurfaceSimNormals` 0x240690, `Safari_CreateSurfaceSims` 0x248960; shared 0x277F60 / 0x278540 / 0x278000 / 0x2784E0 / 0x277FB0 / 0x279950 | both | the shared surface-sim port (as Yozakura's river); dat sections 4-12 |
| E5 | Two 256 x 256 render textures (formats 6 and 0x2E, 0x40000 each) for the water | `Safari_HandleLoad` | both | host render targets (as the other water stages) |
| E6 | Water module (reflection / refraction pass): resets 0x27C9C0 / 0x27CEF0 / 0x27D260; per frame 0x27D840(0 / 1), 0x27DEF0, 0x27EA00, 0x27F200, 0x27CB40, 0x27D160, 0x27DE60, 0x27FBC0; init `0x27DB70(0x240C10)`; `FUN_00286B50(-2.52)` (the water plane) when SubStageID != 0 | shared 0x27C9C0-0x27FE10 (ISLAND_PORT row 23) | both | the shared water-module port; its EFC objects need efc0.xpr |
| E7 | Fighter-in-water flags (areas 0-2: x > 12, z < 2.54; area 3: x -20.2..-5.4, z -9.65..10.1) | `Safari_ProcessFighterWaterZones` 0x2408E0 | fight | port 1:1 (feeds E9 / E15) |
| E8 | Additive billboard pool, 300 entries (object +0x418) | `Safari_ResetBillboardPool` 0x241BC0, `Safari_DrawBillboardPool` 0x241C00 | both | host pool in safari.c |
| E9 | Splash droplets, 200 (gravity 0.002, die below y -2.52; point sprites, texture 0x78D240, objects 0x78D23C) | `Safari_ResetSplashDroplets` 0x241D00, `Safari_CreateSplashDroplets` 0x241D70, `Safari_DrawSplashDroplets` 0x241E60 | fight | host pool; point sprites through the host's path |
| E10 | Shader-drawn effect objects (+0x518 / 0x51C / 0x524, VS constant 0x71; 0x26C140 / 0x26C6C0 / 0x26C980 / 0x26CFE0) and the object list 0x1F, 0x2A-0x3A (0x240A10 -> 0x26BD20) | 0x240AC0, 0x240A10 | both | port with the shared `d2s_rwater` (d2s_mirror.c, done for Aerial Gardens 2026-12-20; AERIALGARDENS_PORT "The water") |
| E11 | Heat shimmer (0x78D1B0) | 0x240BC0 -> shared 0x27ADB0 / 0x27BE10; created by 0x27AED0 in Init; pixel shader freed in Unload | both | the shared shimmer port (Miyama / Island notes) |
| E12 | Lens flare (0x78D7C0: sun at (2800, 1473, -2754)) | shared 0x276910 (Init), 0x2775B0 (update), 0x276EE0 (draw) | both | the shared lens-flare port |
| E13 | Occlusion fades, 35 PVX entries (0x78D24C): step 1.0 on a camera cut else 0.1, a per-area flag, camera state 0x1B special (the rules: "Found while building it"); also 0x245BD0 (0x14B400, `FUN_000622F0` = the fighters' shadow fade: (on, frames, 0) into 0x854DA8, read by 0x62520; 0x102410) | `Safari_ProcessOcclusionFades` 0x249EA0; dat section 8; shared 0x14B4D0 / 0x14B5E0 | both | the shared PVX fades (d2s) |
| E14 | **Animal actors** (0x1F-dword actors, baked-motion player 0xE1820 set clip / 0xE18C0 blend queue / 0xE1970 queue next / 0xE19B0 advance / 0xE2120, 0xE2AC0, 0xE2F60 matrices and draw; shared with Aquarium). Groups listed under the table | `Safari_CreateActors` 0x24B180, `Safari_ProcessActors` 0x24D920, 0x250E20 (0x2506F0 / 0x250B30 group behaviour), 0x2461B0 | both (larger in the flyby) | port the actor player once in the shared core (Aquarium needs it too); safari.c holds the groups; motions from sSV_mot.bin loaded by the host |
| E15 | Head tracking: paired actors (list 0xE45BA0) look at the nearer fighter (+0x48 yaw, clamped) | `Safari_ProcessHeadTracking` 0x240230, `Safari_ApplyHeadTracking` 0x240040 | fight | port 1:1 |
| E16 | Small particle group 0xE45C80 (18 x 0x24, about 6 per set), moves backwards in replay rewind | 0x245400, 0x245780 (draw 0x287DD0), 0x245880 | both | port 1:1 |
| E17 | **Stage events**: a wall hit (`FUN_0014A380`), a prop hit (`Safari_OnPropImpact`) or the replay / net path picks an event id 1-0x10 by area and fighter position (`DAT_00E45DC8`, countdown `DAT_00E45DC4` = 0xC); the animals react (16 handlers 0x242EF0-0x2432C0, 0x249900 / 0x249B40 / 0x249C60 / 0x249D80) and a particle burst starts (0x26E850) | `Safari_HandleStageEvent` 0x242030, `Safari_SelectStageEventById` 0x242360, `Safari_ProcessStageEvents` 0x24D330, `Safari_ApplyStageEventToActors` 0x250FC0, 0x245580 (area 3 pairs) | fight | port in safari.c; trigger from DOA3's wall-hit path (0xA7990 / 0xA8EC0 hook as Koku An's) and the prop hook (D2SProps) |
| E18 | Particle emitter system: resets 0x26E8E0 / 0x26D7D0; 0x26EF50, 0x26DD60, 0x26EBF0(0.8); init 0x26F1D0 (objects 0xFF / 0x100 / 0x101); spawn callback for pool 0xE5B600 with 14 preset positions (`DAT_00E45DCC`) | shared 0x26D610-0x26F1D0; `Safari_HandleParticleSpawn` 0x242640 | fight | **shared, not documented anywhere yet**: port once as a d2s module |
| E19 | Stage SEs: start records 0x151-0x154 on frame 1; event records 0x155-0x158, 0x163-0x169; fall SEs at bone positions (area 1: 0x171 / 0x172, area 2: 0x170); Bass's throw splash 0x17A in area 2 water (floor 5 / 6 / 9, y < -2.52); herd emitters 0x2D0-0x2D3 and 0x316 following actors; animal records 0x15F-0x162, 0x164, 0x166, 0x168, 0x17B-0x185; everything stopped at reset (+0x87) | `Safari_ProcessStageSEs` 0x240C20 | both | d2s SE interpreter; **needs SE_RECS >= 54, SE_EMS >= 82, the bigger bank** |
| E20 | Extra-effect callbacks: slot 1 `LAB_0024ACB0` (not a function yet), slot 3 `StubbedOut`, slot 5 `Safari_DrawExtraEffects` 0x245F00 (shimmer, billboards, droplets, lens-flare draw after the fighters) | `SetExtraEffectFunc` x3 | both | host after-fighters hook |
| E21 | 0x3C-slot callback table 0x78D558 over block 0xE45BB8 (+0xD20) | 0x2446E0 | both | port 1:1 |
| E22 | Round reset: particles, actors, events | 0x24A1A0 (0x2445D0, 0x244650, 0x244970, 0x23F4C0, 0x2F0C0) | fight | safari.c reset hook |
| E23 | 0x2458D0 (0x1023B0 with 0xE45B34 / 0xE45B94: a per-fighter wall query) | 0x2458D0 | fight | for 40 frames after a prop hit, that fighter is left out of the animals' fades (`sfa_hide_frame`) |
| E24 | Replay record / playback | `Safari_RecordReplayStageState` 0x243DE0, `Safari_ApplyReplayStageState` 0x243820 | replay | section 6 |
| E25 | Online send / apply | `Safari_SendNetStageState` 0x2444C0, `Safari_ApplyNetStageState` 0x2443B0 | online | not ported (online off) |
| E26 | Init: flyby flag, stage matrix 0xE45CC0 (translate y +1), actors, 0x250610, 0x249080, particles, water resets, shimmer, lens flare, fades = 1, `FUN_000622F0` (the shadow fade, E13) | `Safari_Init` 0x2510A0 | both | safari.c init hook |
| E27 | Load: work from `DAT_0087D0BC`, buffers 0xE45B08 (0xF160: +0x2000, +0x9D00, +0xD540), 0xE45BB8 (0xD24), 0xE45C80 (0x288), `FUN_00245F50` | `Safari_HandleLoad` 0x24AF50 | both | safari.c load hook (host heap) |
| E28 | Unload: surface sims, shaders, shimmer pixel shader | `Safari_HandleUnload` 0x24B140 | both | safari.c unload hook |
| E29 | Lights, fog, fighter lights, win-pose lights | rows in section 1 | both | d2s.c tables_load by id |
| E30 | Reverb | rooms 81 / 155 | both | the core's room presets |
| E31 | Fighter effect blend ONE | `FUN_00064170` | fight | d2s flag for the id (if the host has the switch) or skip |

**Actor groups** (`Safari_CreateActors`; count in a fight / in the flyby where they differ):

| Group | Count | Details (tentative species) |
|---|---|---|
| 0xE45C50 | 18 (5 picked at random in a fight from 0x78ABCC) | positions 0x78A968, clips 0x78A688 |
| 0xE45C28 | 12 (8 in a fight, 0x78B7F8) | positions 0x78B738 |
| 0xE45C98 | 40, two columns | the herd (0x78ACA4 / 0x78ACB4; paths 0xE45DA4), with SE emitters 0x2D0-0x2D3 |
| 0xE45B04 | 20 in a fight / 60 in the flyby | clusters 0x78B058, counts 0x78B0A8 / 0x78B098 (birds?) |
| 0xE45B38 | 40 | 2 centres 0x78B144, 2 motions 0x78B0C8 (circling flocks?) |
| 0xE45BF8 | 2 | event-driven (0x242EF0) |
| 0xE45D18 | 6 | |
| 0xE45DBC | 23 (13 in a fight) | |
| 0xE45D9C | 6 paired actors (0xF8 each) | list 0xE45BA0; SE and head tracking; area 3; recorded in replays |
| 0xE45B70 | 12 | |
| 0xE45C14 | 2 | **the area-3 animals in the water**, props 1 / 2; SE 0x184 / 0x185; events 0xF / 0x10; clips recorded in replays |

Motion offsets come from sSV_mot.bin (for example +0x102EC8, +0x2B3F8, +0x4DB48). The
fallback clips sit in the XPR.

## 5. Areas, transitions and danger zones

### 5.1 How a fighter changes area (DOA2U)

| From | To | TransitionID | How |
|---|---|---|---|
| 0 | 1 (path, east) | **1** (a stair transition) | knocked or thrown through the east edge (0x21) with x > 5.0, **or any stage-fall throw anywhere on the outcrop** |
| 0 | 3 (river west) | **3** | knocked or thrown through the west edge (0x16) with x <= 5.0, and neither fighter in a stage-fall throw (`FUN_0010BA60`) |
| 1 | 2 (river east) | **2** | at the foot of the path: a stage-fall throw's edge move with **both fighters over DOA2U floor 6 / 7** (`HandleStageFallThrowMoves` 0x10EBE0 calls `FUN_00102DC0` because `IsStairTransition(0x34, 1)`), or a DetectStageFall in area 1 |
| 2, 3 | - | (2) | `GetNextTransitionID` returns 2 from any area but 0. Areas 2 / 3 are closed in by walls, so no fall starts there. The port should not allow one |

* **The open edges.** 0x16 / 0x21 let a fighter through (WallSplatState 3) only when its
  splat trigger is set. Otherwise the edge is a plain stop (state 2).
* **Starting the fall.** DOA2U's `DetectStageFall` 0x107FD0 starts the fall once all the
  fighter's skeleton probes are over floor 15. `GetNextTransitionID` 0x1441B0 (Safari
  case) then picks the TransitionID from the faller's x. The 5.0 split matches the edges:
  east at x about 6, west at x about -6.5.
* **Where the switch happens.** `FUN_00102DC0` is the switch; it is reached through
  `FUN_00145010` and `UpdateWallAndFallingInteractions` 0x108200, TransitionState cases
  0 / 1.
  * **Stair (TransitionID 1):** the switch happens at once (LAB_00108480). After the
    switch, any fighter more than 1.0 above the new ground (area 1's path) gets
    `BeginAirborneStageFall` 0x107F20.
  * **TransitionIDs 2 / 3:** the switch waits until the faller's physics y <=
    `GetGroundHeightWithVault` + the definition's offset.
* **TransitionDefinitions.** Row 0x6A7FA0 = {stage 0x34, type 2 (one shared world frame,
  no shift), +8 = **1.0** (the drop offset; Koku An's is 0)}.
* **Fall damage.** `FUN_00101EC0`: TransitionID 1 = **20**; 2 / 3 = **30**.
* **The other fighter.** It follows with `StartStageTransitionJump` 0x1027B0. Safari has
  no own case there and no anchor in `GetStageTransitionAnchor` 0x14B010, so the jumper
  starts where it stands.
* **Fall landing (west).** `PredictStageFallLanding` -> `FUN_000F55A0` ->
  `FUN_0014AF60` -> `Safari_SelectFallLandingPoint` 0x245DF0 (TransitionID 3 only). The
  landing is the nearest of the 10 points `g_flSafariFallLandingPoints` 0x78D720 (x about
  -10, y -2.6, z -4.5..5.5); if z > 5.5, it is the last point (-9.7, 7.32).
* **Camera.** `ProcessStageTransitionCamera` 0x33780 sets `wStageTransMode` = 0 for
  TransitionID 1 (`FUN_0002FB20`, the generic follow shot that Shrine also uses).
  TransitionIDs 2 / 3 get 0xFFFF, which returns to the preferred camera state: no
  scripted shot.
* **Fade.** None: the areas share one frame, and E1 swaps the draw lists by SubStageID.
* **Round-state carryover.** SubStageID stays where the last round ended. Each round
  starts in area 0 (TransitionID 0 at the round reset, as Shrine). **Check this in a
  test:** the code read here does not show a reset of SubStageID to 0. If DOA2U keeps
  the lower area for later rounds (as Koku An does), copy that.
* **Replay of a fall.** DOA2U's replays re-run the fight, so the fall replays on its
  own. The camera reads the fall mask from the replay frame (+4 & 3,
  `ProcessStageTransitionCamera`).
* **Prop wall type.** `GetPropWallType` 0x1024F0 returns 0x22 when SubStageID != 2, else
  0x20.
* **Prop hits.** `StartWallSplatReactions` 0x107550 always calls `CallPropOnImpact` on
  Safari (no 3.0 distance limit). `ProcessWallSplatAndSlamEffects` 0x107B60 keeps the
  fall without the 3.0 distance check (as Koku An's rule).

### 5.2 Mapping onto DOA3's machinery

Rule: where DOA3 has the same mechanism, feed it DOA2U's data.

| DOA2U | DOA3 | Plan |
|---|---|---|
| DetectStageFall 0x107FD0 (probes over floor 15) | **DetectStageFall 0xA77B0** (Player +0x51 = 0xF) | the same: floor 15 maps to 15 |
| Open edges 0x16 / 0x21 (state 3 with the splat trigger) | DOA3 0xE, the pass-through | map both to 0xE (Koku An's doors) |
| GetNextTransitionID (x <= 5 west, else / throws east; area 1 -> 2) | the tier switch **0xA8510** (overridden for Koku An: `nk_tier_switch`) | generalise the override into a d2s per-stage rule: `d2s_set_area(next)`, next taken from DOA2U's rule (x and `FUN_0010BA60` -> DOA3's stage-fall-throw test) |
| Drop offset 1.0 (TransitionDefinitions +8) | 0xA8420, table 0x21FC58 | give the new id 1.0 (Koku An's entry is 0) |
| Stair transition (immediate switch + BeginAirborneStageFall over 1.0) | no direct equivalent; Koku An switches at DOA3's tier switch | area 0 -> 1: switch at the fall's start (a nk_tier_switch-style hook at fall start), then DOA3's airborne fall (0xA7xxx, the BeginAirborneStageFall equivalent) for fighters > 1.0 above area 1's ground |
| Area 1 -> 2 (throw edge move over floor 6 / 7) | DOA3's stage-fall throw moves (the `HandleStageFallThrowMoves` equivalent) | hook the edge move, test both fighters' **DOA2U** floor (`doa2u_stage_floor_type`) for 6 / 7, then switch |
| Landing points 0x78D720 (west) | PredictStageFallLanding **0xA1F00** | feed DOA2U's 10 points for TransitionID 3 |
| Other fighter's jump 0x1027B0 | 0xA6F80 / 0xA2AF0 | DOA3's own: no anchors, as DOA2U |
| Fall damage 20 / 30 | DOA3's per-stage fall damage | a d2s per-area value |
| Camera: follow shot (1) / none (2, 3) | DOA3 camera state 6 (0x21DD0); `nk_fall_camera` | use DOA3's state 6 for TransitionID 1; nothing scripted for 2 / 3 |
| Move boundary, area 2 (section 5.3) | **0xAA8C0** rule | `move_bounds_src` case 0x34, area 2 -> 0x440BA8, 1 set |
| Wall splats on 0x12 / 0x17 / 0x1F | **StartWallSplatReactions 0xA7990**, **IsFullWallSplatType 0xAB240** (0x14 / 0x15 low) | via the CUT map (section 3); no new code |
| Prop hits (3 props) | 0xA7990's prop case; `d2s_prop_reaction` (Lost World 0x11AAE0) | D2SProps for 0x34 (section 5.4) |

### 5.3 Danger zones and boundaries

* **QueryStageBoundaryAndDangerWalls** 0x105380 has no Safari fall edges (branch 3).
  * Branch 4: **area 2 only**, 1 set at 0x440BA8 -> `g_flSafariMoveBoundsArea2` 0x440B80:
    (21, 8), (19.1, 7.7), (18.7, 10), (20.7, 10.4), (21, 8), wall type 0x11.
  * The polygon surrounds prop 0 at (19.96, 9.04). It stops a throw or hold carried up
    high from passing through the post.
* No damage floor (DOA2U has none; do not map anything to DOA3 7).
* No over-the-wall falls (section 3).

### 5.4 Props

| Prop | Where | Collider | Disabled when |
|---|---|---|---|
| 0 | static at (19.958, -2.5, 9.04), area 2 (a post or tree) | cylinder r 0.35, h 2.1 (0x78D678) | never |
| 1 / 2 | the two moving animals in area 3 (actors 0xE45C14 +0x24 / +0xA0, yaw +0x30 / +0xAC) | a box about 0.35 x 1.2 x 1.2, offset 0.95 along the yaw (0x78CE08), widened by 0.1 / 0.35 when `FUN_00245DA0` == 0 | their position is NaN or beyond 30 |

`Safari_OnPropImpact` 0x245290 fires `Safari_HandleStageEvent` (E17). The DOA3 plan:

* D2SProps with a per-frame position callback for props 1 / 2, which move;
* the reaction is Lost World's (`d2s_prop_reaction`), as Koku An's snowman;
* the area-3 win spots (`Safari_SelectWinPositionArea3`) follow the animals too.

## 6. Replays

DOA2U records the stage into each replay frame (`Safari_RecordReplayStageState`
0x243DE0) and plays it back (`Safari_ApplyReplayStageState` 0x243820, in
BATTLE_STATE_REPLAY or OVER with 0x875C10 == 4).

| ReplayData | Holds |
|---|---|
| +0x44 | bits 0-1: the stage-event fighter (3 = none, `DAT_0078A674`); bit 2: `DAT_00E45B7C` |
| +0x45-0x48 | area 3: clip id of each of the 4 paired-actor slots (0xFF none) |
| +0x49-0x4C | their clip frames |
| +0x4D-0x50, +0x51-0x54 | their actor state bytes (0xE45C70 +0x16 / +0x1C per slot) |
| +0x55-0x58 | the moving animals' (0xE45C14) clips and frames |
| +0x59, +0x5C | `DAT_00E45DB0` +6; a short |

* **Playback in DOA2U.** It re-fires the stage event and restarts the paired actors'
  clips (0xE1820). The river UV scroll (E3) and the particle group (E16) run backwards
  on a rewind (0x8A7ED4).
* **In DOA3** replays re-run the fight (ReplayRecordFrame 0x99F10 / ReplayPlayFrame
  0x99D00). `ReplayApplyStageState` 0x9A250 re-runs SetupFloorAndWalls on an area change,
  so the d2s area hook must answer it (`d2s_set_area`, as Koku An).
* **The plan for safari.c:**
  * keep a per-frame record of {event fighter / id, the paired-actor and animal clips and
    frames, `d2s_area`};
  * at the replay's start, restore the first frame's state;
  * while it plays, fire events from the record;
  * at the end, restore the live state;
  * use the `d2s_reel` / `d2s_replay` / `d2s_live_fight` helpers;
  * reseed a host RNG per replay so the herds repeat.

## 7. Risks, open questions, build order

**Risks / open questions**

1. **Memory.** sSV_mot.bin is 2 MB and has no DOA3 slot. The host must load it (AFS read
   into host heap) and hand the actor player pointers into it. env_SV.wva (614,396 bytes)
   is over the stage SE slot (0x36000). Both need the shared-core fixes in section 8.
2. **SE limits.** 54 records / 82 emitters, against SE_RECS 8 / SE_EMS 12.
3. **D2S_AREAS 2 -> 4**, and the converter's 8-section arrays.
4. **Stair transition.** Done in the shared core (guide 23.5).
5. **Not identified:**
   * what cutscene 0x8D shows;
   * extra-effect slot 1 `LAB_0024ACB0`;
   * 0x2458D0;
   * the animal species;
   * whether SubStageID resets to 0 between rounds (test in DOA2U).
6. **The particle emitter system** (0x26D610-0x26F1D0) and the **baked-motion actor
   player** (0xE1820 family) are shared and unported. Safari cannot look right without
   both.
7. **DOA3 floor 7 is a damage floor.** Never pass DOA2U 7 through.

## 8. Notes for the shared core / other agents

* **Prop table base.** It is **0x6E3360** (`GetPropCount` 0x14A1AE, `GetPropInfo`,
  `IsPropInactive`, `CallPropOnImpact`). Non-zero rows: 0, 1, 3, 8, 0xD, 0xF, 0x13, 0x1F,
  0x21, 0x30, 0x31, 0x34, 0x37, 0x39. "0x6E3480[id] = 0" in other port docs reads the
  wrong table.
* **D2S_AREAS** is 2: Safari needs 4 (Great Wall, Suspension Bridge and others likely
  more). The converter's `at[8]` / `out_src[8]` cap a stage at 8 out sections; Safari
  needs 13.
* **Stage SE bank and limits.** env_SV.wva 614,396 bytes; SE_RECS >= 54, SE_EMS >= 82.
* **Stage extra model** (0x693350): Biolab 0x18 -> fighter 0x1B; Suspension Bridge 0x39
  -> 0x17 / costume 2; Safari 0x34 -> 0xFE / 0. Fighter 0xFE resolves through 0x694000 to
  file 0x2E0 (736). Any port of these stages needs a host loader for the extra file.
* **Baked-motion actor player** 0xE1820 / 0xE18C0 / 0xE1970 / 0xE19B0 / 0xE2120 /
  0xE2AC0 / 0xE2F60 is shared with Aquarium. **Particle emitters** 0x26D610-0x26F1D0
  (create 0x26F1D0, reset 0x26E8E0 / 0x26D7D0, burst 0x26E850, tick 0x26EF50, draw
  0x26DD60, 0x26EBF0) are undocumented elsewhere. Port each once.
* **`ClassifyWallSplatOnWallHit`** 0x103E30: types 0x21 and 0x16 are pass-through (state
  3) when `FUN_00102DA0` (the splat trigger) is set. DOA2U 0x21 is a wall type here, not
  Crimson's stage id.
* **`GetNextTransitionID`** falls through to `return 1` after a `break`.
* **`IsStairTransition`** 0x101D60: Shrine and Safari, TransitionID 1.
* **`HandleStageFallThrowMoves`** 0x10EBE0 calls the switch when both fighters are over
  floor 6 / 7 during a stair transition's edge move.
* **`FUN_00101EC0`** (fall damage) Safari: 20 / 30. **`GetPropWallType`** 0x1024F0
  Safari: 0x22 / 0x20 (area 2).
* **`ProcessStageTransitionCamera`** 0x33780 Safari: mode 0 for TransitionID 1, else
  0xFFFF.
* **`FUN_0014AD30`** (0x6E4210[stage] = {x, z, yaw, area} win spots, by SubStageID) is
  called through `FUN_0014BFE0` (from 0xC99E0) and `FUN_0014C040` (from 0x110FD0, the
  winner's walk to the spot). Safari overrides both for area 3. **`FUN_0014AF60`**
  (from `FUN_000F55A0` in `PredictStageFallLanding`) is the per-stage landing point;
  Safari's case is `Safari_SelectFallLandingPoint`.
* **`FUN_0014C0B0`** returns the same value for Safari (dead case, as Miyama noted).
* **Story:** `StoryModeDefs` 0x692658 (0x54 per story id: 7 x 12 bytes, stage at +6),
  `CharacterIDToStoryID` 0x6959C0, the story random pool 0x692BA4.
* **Start positions:** 0x693230 rows are {stage, area, pointer}; Safari has none.
* Not touched in Ghidra: 0x105380, 0x143B10, 0x10EBE0, 0x1441B0, 0x101D60, 0x103E30,
  0x101EC0, 0x1024F0, 0x33780, 0x14AD30, 0x14AF60, 0x14BFE0, 0x14C040, 0xF55A0, and
  every DOA3 function.

## 9. Ghidra changes (DOA2.xbe)

**Functions renamed (all with plates ending "doa3-recomp: ..."):**

* Grounds: `Safari_CreateGroundArea0` 0x1428E0, `Safari_CreateGroundArea1` 0x1429B0,
  `Safari_CreateGroundArea2` 0x142A90, `Safari_CreateGroundArea3` 0x142B70.
* Load / unload: `Safari_HandleLoad` 0x24AF50, `Safari_HandleUnload` 0x24B140.
* Water: `Safari_CreateSurfaceSims` 0x248960, `Safari_ProcessSurfaceSimNoise` 0x240390,
  `Safari_ProcessSurfaceSimDrops` 0x240450, `Safari_ProcessSurfaceSimWaves` 0x240600,
  `Safari_ApplySurfaceSimNormals` 0x240690, `Safari_DrawScrollingWater` 0x23FB00,
  `Safari_ProcessFighterWaterZones` 0x2408E0.
* Pools: `Safari_ResetBillboardPool` 0x241BC0, `Safari_DrawBillboardPool` 0x241C00,
  `Safari_ResetSplashDroplets` 0x241D00, `Safari_CreateSplashDroplets` 0x241D70,
  `Safari_DrawSplashDroplets` 0x241E60, `Safari_DrawExtraEffects` 0x245F00.
* Sound and events: `Safari_ProcessStageSEs` 0x240C20, `Safari_HandleStageEvent`
  0x242030, `Safari_SelectStageEventById` 0x242360, `Safari_ProcessStageEvents`
  0x24D330, `Safari_ApplyStageEventToActors` 0x250FC0, `Safari_HandleParticleSpawn`
  0x242640.
* Actors: `Safari_CreateActors` 0x24B180, `Safari_ProcessActors` 0x24D920,
  `Safari_ProcessHeadTracking` 0x240230, `Safari_ApplyHeadTracking` 0x240040,
  `Safari_ProcessOcclusionFades` 0x249EA0.
* Falls and win spots: `Safari_SelectFallLandingPoint` 0x245DF0,
  `Safari_SelectWinPosition` 0x24AC80, `Safari_SelectWinPositionCamera` 0x24AC50,
  `Safari_SelectWinPositionArea3` 0x245950.
* Replays and online: `Safari_RecordReplayStageState` 0x243DE0,
  `Safari_ApplyReplayStageState` 0x243820, `Safari_SendNetStageState` 0x2444C0,
  `Safari_ApplyNetStageState` 0x2443B0.

**Plates extended** (a "doa3-recomp:" line appended): `Safari_Init`,
`Safari_UpdateAndDraw`, `Safari_Lifecycle`, `StageSurfaceSE_Safari`.

**Globals:**

* `g_flSafariFallLandingPoints` 0x78D720 (float[40]);
* `g_dwSafariPropInterface` 0x78D668 (dword[4]);
* `g_flSafariMoveBoundsArea2` 0x440B80 (float[10]);
* `g_flSafariWinPositions` 0x6E3840 (float[60]; the yaw and area fields are dwords).

Saved with `save_all_programs`. No DOA3 (Default.xbe) writes.

## Offscreen buffers and bloom (2026-12-23)

The rule for every stage is STAGE_IMPORT_GUIDE.md section 29. On this stage:

* **Offscreen buffers** (Xbox size x Reflection resolution):
  * The water's mirror target, 256 x 256.
  * The shimmer target, 256 x 256 (params 0x78D1F0).
  * DOA3's own water pass (`d2s_fx_water_init`): its guest targets.
* **Bloom**: none in DOA2U.
