# Aquarium (DOA2 Ultimate) as a DOA3 stage: research notes and status

Follows [STAGE_IMPORT_GUIDE.md](STAGE_IMPORT_GUIDE.md). The stage code is
`doa3/src/game/recomp/aquarium.c` (prefix `aq_`). It reads every DOA2U table from the
player's DOA2.xbe at run time (`aq_boot`) and the morph data from the dat's sections.
Every DOA2U function and table named here is also in the DOA2.xbe Ghidra project, under
the prefix `Aquarium_` / `g_..Aquarium..`. Each function's plate ends with a
"doa3-recomp: aquarium.c ..." line that names its port.

## Status

| Step | State | Where |
|---|---|---|
| 0 Shared-core changes (replayer, section count, dat budget, D2S_COUNT, SE records, shimmer, morph runtime) | done by the core: the 1 MB dat region, D2S_COUNT, the `splat_pick` / `late` hooks, d2s_fx (texanim, morph, shimmer). the Aquarium k_g row sets `late` / `splat_pick` / `replay` (d2s.c, checked 2026-12-22) | doa2u_stage.c, d2s.c, d2s_fx_*.c |
| 1 Files, T: names, a DOA3 id, file row | done (rollback.486): DOA3 id 0x4E, select row 0x11 (DOA2U's rows 16-20 are on both lists: singles and Tag, rollback.490 reads them from DOA2.xbe), dmy.bin bank 31, dip switch Aquarium2U; STAGE_IMPORT_GUIDE.md 22 | doa2u_stage.c, d2s.c |
| 2 Ground, walls, floor | done (rollback.486): 163 x 163, 65 walls; dat 320,928 bytes (20 sections); bank 93,172 | doa2u_stage.c |
| 3 Stage Select row in the **Tag** list, art, flyby (script 0x59), reverb rooms, lights, fog | core row in place (D2S_LIST_TAG); lights and fog come from `d2s_tables(D2S_AQUARIUM)`. Not hand-tested (no disc data here) | d2s.c, aquarium.c |
| 4 Danger zone: the move-dependent boundary (0x105380 case 0x36) | done: `move_bounds_src` case 0x36 -> 0x440C38. Hand check open | d2s.c |
| 5 Stage code: the effect inventory below | **implemented**: every row has code; `aq_boot` returns 1 (the stage is on). It compiles; it has not run (no disc data) | aquarium.c |
| 6 Replays, rollback, flyby, random picks | 2026-12-22: `aq_replay` records the cables' pose and the Tag fade per record, `replay_apply` shows them in the KO replay (section "Replays"); the replay-start reset is taken without running Init (as DOA2U); the rest by design (host RNG, host-side state, reset on `d2s_take_reset`); hand checks open (checklist item 14) | aquarium.c, d2s.c |

## The DOA2U stage

| | |
|---|---|
| STAGE_ID | 0x36 (Aquarium), one area (no SubStageID use) |
| Files | `StageFileIDs` 732 / 733 = datahdd.afs **194 / 195**: `stage_SEA.xpr` 4,704,256 bytes (138 objects, 155 textures), `sSEA_dat.bin` **321,176 bytes** (20 sections) |
| Sound bank | `env_SEA.wva` (datahdd.afs 419, 61,240 bytes). It has **no ambience loop**. Its only use is the three wall-hit sounds (below) |
| Callbacks | `StageDrawFuncTables` 0x6E2F78 + 0x36 * 4 -> 0x77E160: `Aquarium_Init` 0x225B50, `Aquarium_UpdateAndDraw` 0x2295F0, `Aquarium_Lifecycle` 0x2296C0 (msg 1 `Aquarium_Load` 0x2288A0, msg 2 frees the shimmer's pixel shader) |
| Code | 0x223B80-0x229700: 33 functions (all `Aquarium_*`) |
| Props | none: 0x6E3360 + 0x36 * 4 = 0 (checked at the right base, rollback.486; the second system 0x6E3480 is 0 too) |
| Footsteps | `GetStageSurfaceType` 0x14A4C0 returns 0 for 0x36 (no stage surface); the body-fall second sound does not apply |
| Stage Select | DOA2U select row **20** of `g_abStageSelectRows` 0x6E22A4: name sprite 0x4A, preview 0x1E (set 5, spStgsel.xpr). Row 20 is in the **Tag list** (below) |
| Reverb | rooms 83 / 157 (0x6E3128 + 0x36 * 8) |
| Flyby | 0x63FC90 + 0x36 * 8 -> list 0x63FC88, 1 script, id 0x59 |
| Stage SE row | {19, 25, 25}: records 427-429 (0x1AB-0x1AD), emitters 880-882 (0x370-0x372, SE 0x4000 / 0x4001 / 0x4002, no attenuation). Each record's script: select its emitter, op 5, op 0, op 6 (1), end |
| Fog | row 0x6C9318 + 0x36 * 0x20 (mode 3, blue-green, near 10, far 115). A second fog `g_abAquariumAltFog` 0x77EC9C (1 entry, a lighter blue, 10-130) is used by placements whose fog byte is 0 |
| Lights | stage 0x6C9BF8, fighters 0x6CF4B8, win pose 0x6D4D78 (rows for 0x36 exist) |

### Category: Tag (singles only through Random)

`SetupSelectionIDArraySpan` 0x1354A0 builds DOA2U's Stage Select list from the first
bytes of 0x6E22A4, read as {start, count} per mode. Singles use rows 0-15 and Tag uses
rows 16-20. Random (row 21, id 0x15) is appended to both. The Tag rows are 0x09, 0x38,
0x37, 0x33 and **0x36**, so on DOA2U's Stage Select **Aquarium is a Tag stage only**.

DOA2U's Random has its own pools in `GetRandomStageBattleRecord` 0xC4460:
* Tag uses `RandomTagStages` 0x692BC8: 0x09, 0x37, 0x38, 0x33, 0x36.
* Singles use 0x692BD0, 21 stages. This pool includes the five Tag stages, Aquarium among them.

So DOA2U's singles Random can land on Aquarium, but its singles Stage Select never shows it.

`Aquarium_Init` also tests `IsTagBattle`. In a Tag fight outside the flyby it uses
variant 1, with fewer fish and no path mover.

Proposal: give Aquarium DOA3's Tag list (from row 9), with Tag Random. **Open for the
user:** should it also join the singles Random pool, as in DOA2U? It is not determined
which DOA2U automatic modes (Arcade / Survival / Watch, through `RandomizeStageList`
0xC4610 and the list at 0x8A3994) include 0x36.

### The dat and DOA3's 0x48000 budget

> **Update (rollback.485):** the port now allocates 0x140000 per stage slot, with a 1 MB dat region (work area at base + 0x100000, preload cap 0x100000). Any DOA2U dat fits whole; see guide 5. The size problem below is history.

**The limit is the buffer itself, for both loads.**
* DOA3's bank allocator (the loop at 0x8AAA0, in 0x8AA50-0x8AAE0) allocates 0x88000 bytes
  per stage slot:
  * the dat region is the first **0x48000** bytes (`[0x5A0D74 + slot * 12]`);
  * the slot's 0x40000-byte stage work area starts right after it (`[0x5A0D78 + slot * 12]`).
* `LoadStageFiles` 0x86120 loads the whole dat with no cap.
* `ProcessStagePreloadStep` 0x840D0 caps the preload at 0x48000.

A dat larger than 0x48000 therefore overruns the stage work area on a normal load, and
the preload truncates it. DOA3 stage code reads that work area: the generated code has
more than 20 readers of 0x5A0D78.

| | bytes |
|---|---|
| Raw `sSEA_dat.bin` | 321,176 |
| Section 0 (the ground) converted (walls lose their y) | about 54,200 |
| Section 1 (occlusion volumes, 3,192) + sections 2-19 (morph / motion data, 266,616) | 269,808 |
| Converted dat, all 20 sections | about **321,000**: over 0x48000 (294,912) by about 26 KB |
| Converted dat, sections 0 and 1 only | about **58,000**: fits |

Sections 2-17 are the four morph actors' data, and sections 0x12 / 0x13 are the path
mover's motion. Only the host's aquarium.c reads them, since DOA3 code never does. The
converter should keep sections 0 and 1 in the guest's LNK dat. The host should load
sections 2-19 from the raw dat into host memory (or xbox_HeapAllocHigh) when the stage
loads. That fixes the size without a change to DOA3's allocator.

## Ground

| | |
|---|---|
| Setup | `SetupFloorAndWalls` 0x143B10 case 0x36 -> `Aquarium_InitGroundData` 0x1438B0 (0xBB bytes): Ground::Data only |
| Grid | cell 0.25, scale 1024, **163 x 163** cells, ref y **0.0**, min / max -20.25 / 20.25 on both axes, **65 walls** |
| Data | dat section 0: {grid +0x18, verts +0xCFAC, defs +0xD2B8, end +0xD4C0}, 65 wall vertices |

**`replay_ground` cannot replay this function today.** It knows only three forms:
`movss xmm,[c]`, `movss [f],xmm` and `mov dword [f],imm32`. The function also uses:
* `XORPS XMM0,XMM0` (0F 57 C0), for ref y = 0. The replayer would store the stale 1024.0.
* `MOV EAX,0xA3` (B8) + `MOV [0xE0D6AC],EAX` (A3 moffs), for the counts. The replayer misses both stores.

### Floor histogram and DOA3 mapping

DOA2U gives the arena's values no special behaviour:
* no slip (5 / 6 / 9);
* no fall edge;
* surface 0.

Aquarium is not in `CheckSecondaryFallOverStage` 0x101C00, `IsStageFallOverWallAllowed`
0x101B80 or the fall-edge branch.

| DOA2U value | cells | where | DOA3 |
|---|---|---|---|
| 1 | 4,024 | the bowl-shaped arena (r < about 9; heights 0 to about 1.0 above ref + 1) | 0 |
| 4 | 448 | the raised back area (z -5 to -9, \|x\| < 4) | 0 |
| 15 | 22,097 | outside | 8 |

### Walls

The wall vertex y is 1.0, below the ground's 1.75-2.0. The converter drops the y anyway.

| DOA2U type | count | where | DOA3 |
|---|---|---|---|
| 0x12 | 20 | full walls: the glass panels between the pillars (r 9.44) and the back-post notches (z -10.01) | 10 (as Koku An) |
| 0x1A | 29 | "always low" (`IsLowWallSplat` 0x1062E0): the pillar faces (r 8.81-9.51) and the back rope barrier (z -10.22, x -5.14 to 5.14) | 0x14 (as Koku An; check DOA3's 0x14 gives the low splat) |
| 0xFE | 16 | the outer bound (r 22.8) | kept |

No CUT is needed.

## Effect inventory

The work block is aqWork = `StageDataAddresses[slot][2]` (0xE3BA30); its scratch is at
0xE3BA38. The fields:
* +0x44 frame parity, +0x45 variant, +0x48 fade, +0x4C fade speed;
* +0x50 placements, +0x54 path groups (0x2D600 B), +0x58 actors, +0x5C sprites;
* +0x60 movers, +0x64 kelp, +0x68 sort nodes, +0x6C cables, +0x70 UV scroll.

Variant +0x45 is 0, or 1 in a Tag fight outside the flyby. It is 2 when the draw budget
(FUN_00116AD0) is over 1000; variant 2 uses low-poly fish and no jellyfish.

`Aquarium_UpdateAndDraw` 0x2295F0 does three things:
* It moves the fade +0x48 down by +0x4C (0.2, or 0.5 in variant 2) while the Tag partner
  flag 0x8A8C7C is set in a fight, with both fighters shown and no cutscene. Otherwise
  the fade rises by 0.05. It is clamped to 0..1.
* It builds the stage matrix: world, translated by (0, 1, 0).
* It runs `Aquarium_Update` 0x228AC0, then `Aquarium_Draw` 0x228FF0.

A reset (slot +0x87) stops the SEs in the list `g_awAquariumStopSE` 0x77ED40.

| Effect | DOA2U | Status |
|---|---|---|
| Placement draw: 65 entries (`g_abAquariumPlacements` 0x77E170, 0x2C each). Each has a draw mode: 0 opaque, or 0x400 when alpha < 1; 1 DrawObjectEx 0x100; 2 if visible; 3 0x400; 4 0x700; 5 an alpha-ref cutout (0x288C00, 0x702). Its blend byte selects additive (1) or INVSRCALPHA, and bit 7 scales alpha by 0.99995. Its fog byte is the stage fog (0xFF) or the second fog (0). Counts: mode 0 x29, mode 4 x16, mode 4 additive x10 (light shafts, objects 0xF, 0xC, 4-0xB), mode 5 x7, object 0xD blend 0x81 with fog 0 | `Aquarium_Draw` 0x228FF0 | done: `places_draw` (all 6 modes, blend byte, bit 7, fog byte) |
| Occlusion fades: placements whose occlusion volume (+0x22, dat section 1) blocks the camera-to-fighter line fade out. The step is 1.0 on a camera cut and 0.1 otherwise. The flyby is driven by the camera alone | `Aquarium_Draw`, 0x14B4D0 / 0x14B5E0 | done: `places_draw` (section 1 volumes; step 1.0 on a cut from `camera_cut`, else 0.1) |
| Glass (rule 9): object 0x54, a mode 1 additive placement with the fade flag (alpha x +0x48), 35 materials with op presets 3 / 4 / 5 and texgen preset 1 (environment reflection); object 0x85 the same way. Object 0x5F also uses texgen 1 | `Aquarium_Draw`, `SetupDrawObjectTextures` 0x286D30 (op presets 0x7AFFC8, texgen 0x7B018C) | done through the material flags and the DOA3 converted materials; texgen preset 1 to be checked by eye |
| Glass fade in Tag: the fade +0x48 drops while the Tag partner flag is set (the glass and the shimmer fade with it) | `Aquarium_UpdateAndDraw` 0x2295F0 | done: `aq_draw` (partner flag: DOA3 player 2/3 +0x52, a guess) |
| Material flags at load on objects 0x89, 0x54, 4-0xB, 0xF, 0x7E, 0x85, 0xD, 0xC | `Aquarium_Load` 0x2288A0 -> SetXPRObjectRenderFlags 0x2862C0 | done: `stage_load` -> `d2s_fx_render_flags` |
| Texture-frame animation A (32 frames) on objects 0xF and 0x71-0x78 (caustic light) | `Aquarium_Update`, `g_abAquariumTexAnimA` 0x77ECC0, FUN_00286330 | done: `texanim_update` |
| Texture-frame animation B (31 frames) on objects 0xD and 3 | `g_abAquariumTexAnimB` 0x77ED00 | done: `texanim_update` |
| UV scroll on objects 4-0xB (light shafts, U speeds of a few 1/10,000 per frame) | `g_abAquariumUVScroll` 0x77ED48, FUN_00286620 (VB rewrite) | done: `uv_update` (`d2s_fx_uv_scroll`) |
| Kelp: 5 strands (object 0x58) sorted back to front, sheared sway. Objects 0x59-0x5C drawn as cutouts first | `Aquarium_DrawKelpAndProps` 0x223C10, `g_abAquariumKelp` 0x77EDF0 | done: `kelp_draw` |
| Fish schools: 38 / 18 / 13 path groups by variant (`g_dwAquariumPathGroupVariants` 0x780378), 4-22 fish each on Catmull-Rom paths (0x77F0A8 ...; parameters 0x77EEC8 ...). The fish objects are 0x1C-0x21, 0x29, 0x2B-0x2E, 0x34 and 0x47-0x4F; variant 2 uses the low-poly 0x38-0x43. Light set 3 is forced, and each group fades by the camera and the fighters' heads | `Aquarium_InitPathGroups` 0x223F70, `_UpdatePathGroups` 0x2243F0, `_DrawPathGroups` 0x225E00, `_ComputeSplinePoint` 0x223EC0 | done: `groups_init` / `_update` / `_draw` (variants 0 / 1) |
| Morph actors (large animals): 4 rows (`g_abAquariumAnimActors` 0x780390; objects 0x23 / 0x72 / 0x22 / 0x71 ... 0x2F / 0x77 / 0x30 / 0x78; dat sections 2-9). Their count is 4 / 2 / 0 by variant. Morph double buffer. A second additive caustic pass uses texgen CAMERASPACEPOSITION, TFACTOR = up-dot x 0.5 and ZBias 1 | `Aquarium_InitAnimActors` 0x224770, `_ResetAnimActors` 0x2248F0, `_UpdateAnimActors` 0x226310, `_DrawAnimActors` 0x226800; PrepareMorphBlockRuntime / ApplyMorphBlock | done: `actors_*` (d2s_fx_morph). Caustic pass approximated (below) |
| Path mover (one large swimmer, objects 0x32 / 0x33, motion sections 0x12 / 0x13, 11 waypoints far outside the arena, 16-state machine, morph blend). It is off in Tag, in the flyby and over the draw budget (0x116AC0 / 0x1169B0) | `Aquarium_InitPathMovers` 0x225530, `_ResetPathMovers` 0x2255E0, `_UpdatePathMovers` 0x226D50, `_DrawPathMovers` 0x2257E0; `g_dwAquariumMover` 0x780620, `g_flAquariumMoverPath` 0x780570 | done: `mover_*`, all 16 states; off in Tag and the flyby |
| Jellyfish: 10 sprites (object 0x28, additive 0x700, pulsing scale) from `g_flAquariumJellyfishBase` 0x780440. Skipped in variant 2 | `Aquarium_InitFallingSprites` 0x2249B0, `_UpdateFallingSprites` 0x224AD0, `_DrawFallingSprites` 0x224CA0 | done: `jelly_*` |
| Swinging cables: 4 (object 0x10, a 6-step curve; their alpha follows placement 62, object 0x5F), kicked by back-wall hits; spring 0x780560 | `Aquarium_InitSwingCables` 0x224E30, `_UpdateWallHitsAndCables` 0x224EB0, `_DrawSwingCables` 0x2252F0, `_DrawObjectBetweenPoints` 0x2251C0, `_SegmentWithinRadius` 0x225960; `g_flAquariumCableEnds` 0x7804E0 | done: `cables_*`, kicked in `wall_hits` |
| Wall-hit sounds (sound only; no gameplay effect). For a fighter with WallSplatState 1: z >= -9 plays record 0x1AB. On the back wall, x in a cable zone (\|x\| 0.75-1.74 or 2.26-3.25) kicks that cable and plays record 0x1AC, emitter 0x371 at (x, 2.72, z). Any other \|x\| <= 4.5 plays record 0x1AD (emitter 0x372); beyond that, 0x1AB | `Aquarium_UpdateWallHitsAndCables` 0x224EB0 | done: `aq_splat_pick`; **needs the core to set `splat_pick`** in the k_g row |
| Shimmer (water refraction, rule 9). 0x27B070 copies the back buffer through pixel shader 0x7AF5D8 (noise du / dv, two scrolling layers) into a 360 x 480 target. 0x27BE10 then draws the dome object 0x89 (r 16.5 about (0, 6.47, -5.28)), with stage 0 sampling the distorted frame through the projection and stage 1 texture 0x9A. Its alpha is TFACTOR = fade +0x48, blend SRCALPHA / INVSRCALPHA, z test on and z write off. It is drawn only while +0x48 > 0. Parameters: `g_dwAquariumShimmerParams` 0x77EE68 and `g_abAquariumShimmerItem` 0x77EE88 | `Aquarium_CreateShimmer` 0x225D90, shared FUN_0027AED0 / 0x27ADC0 / 0x27B070 / 0x27BE10 | done: `shimmer_*` (d2s_fx_shimmer, host capture marker 0xB2), alpha = fade; the stage-1 mask texture 0x9A with ALPHAKILL since rollback.494 (below) |
| Depth-only occluder: after the fighters, object 0x56 is drawn with COLOR_MASK 0 (extra-effect slot 1). Slots 0, 3 and 5 are stubbed | `Aquarium_DrawDepthOccluder` 0x223B80 | done: `aq_fx1`, extra effect 1, before the fighters' hair (2026-12-23) |
| Fog: the stage fog, and the second fog for placements with fog byte 0 | 0x6C9318 row, 0x77EC9C | done: `apply_fog` |
| Reverb: rooms 83 / 157 | 0x6E3128 | core (d2s.c) |
| Lights: stage, fighters and win pose rows | 0x6C9BF8 / 0x6CF4B8 / 0x6D4D78 | core; light set 3 for the fish via `light3` |
| Net / replay wall-hit sync: WallSplatState bits are sent online and recorded in replay +0x44 | `Aquarium_NetSyncWallHits` 0x2259F0, `Aquarium_ReplaySyncWallHits` 0x225A70 | replay: done, `aq_replay` / `replay_apply` (the recorded cable pose, section "Replays"); net: not ported (DOA3's net play does not use it) |
| Frame cost: `Aquarium_ScratchAlloc` 0x225CE0 and the budget checks pick variant 2 and drop the mover | Init, 0x116AC0 | decided: variant 2 is never picked on PC |

There are 23 rows. The XPR needs no stream 2 / 3 and no more than 4 texture stages, so
the converter takes it as is.

### Port notes: approximations and gaps (aquarium.c)

* "Behind a wall" for the occlusion and fish fades uses DOA2U's floor type > 14 at the
  point (`behind_wall`), not FindNearestWallForFighter's signed distance.
* The kelp sort is by eye distance; the strands are alpha-tested and unblended, so the
  order does not change the picture.
* The actors' sphere culling is dropped (DOA3's converted objects keep their streams at
  +0x10, not DOA2U's bounds).
* The actors' caustic pass: DOA2U's texgen CAMERASPACEPOSITION is emulated by writing
  world (x, z) x 0.25 into the caustic object's UVs; its TFACTOR alpha (up-dot x 0.5) is
  carried as the draw alpha; ZBias 1 is not carried.
* The Tag partner flag (DOA2U 0x8A8C7C) is read as DOA3 player records 2 / 3 +0x52
  (shown). Confirm in a Tag fight.
* The wall-hit SE emitter is placed at the fighter's bone 0 by the core, not at DOA2U's
  (x, 2.72, z). The reset's stop list 0x77ED40 (SE 0x4000-0x4002) is not run: the core's
  `se_reset` stops only `splat_em`, which is -1 for a `splat_pick` stage.
* Not ported: `Aquarium_NetSyncWallHits` (DOA3's net play does not use it), `Aquarium_ScratchAlloc` (host state), variant 2 (the draw budget).

### Core changes needed (d2s.c, not this file)

1. Done (the row is in d2s.c as below). The k_g row for Aquarium:
   `{ 0x11, 31, -1, 0, { 0, 0 }, aq_boot, aq_draw, aq_surface, NULL, NULL, NULL, aq_late, D2S_LIST_TAG, aq_splat_pick, NULL, NULL, aq_replay },`
   (`late` is the 12th field, `splat_pick` the 14th, after `lists`; `event` and `head_hit`
   are NULL; `replay` is the 17th). All three are declared in aquarium.h. Without them
   there are no wall-hit sounds and no depth occluder, and the KO replay's cables do not
   swing (the live fight's still do).
2. `se_reset`: for a `splat_pick` stage, stop the SEs of every record's emitter
   (Aquarium: 0x4000-0x4002), as DOA2U's 0x77ED40 list.
3. Optional: a ZBias / texgen path for the caustic pass, if the approximation shows.

### Hand-test checklist (DOA3_SINGLE_WINDOW=0, Logging=1, dip switch Aquarium2U)

1. Tag battle -> Stage Select: Aquarium is in the Tag list (not singles); Random can pick it.
2. Load: the log has no "its tables could not be read from DOA2.xbe"; with the test switch (`d2s_test`) "init: variant 1, N schools" (Tag); the stage draws (pillars, glass, rope).
3. Glass and dome: the shimmer ripples the background behind the dome (object 0x89).
4. Tag fight, a tag throw (partner shown): the glass and shimmer fade out, then back in.
5. Light shafts scroll slowly (UV scroll); caustic light flickers (texanim A/B).
6. Kelp sways; fish schools swim their paths and fade near the camera and fighters.
7. Jellyfish pulse and drift; they are additive.
8. Splat a fighter on the back wall (z < -9) between the posts: the cable there swings
   and record 0x1AC plays; elsewhere on the back wall 0x1AD; on the glass 0x1AB (needs
   core change 1; `d2s_test` logs "wall splat: P1, record ...").
9. Depth occluder: nothing shows through object 0x56 (needs core change 1).
10. The four large animals move (morph) with the additive caustic pass on top.
11. A non-Tag fight (Random singles or a versus pick by dip switch): the path mover swims
    far outside the arena; it is absent in Tag and in the flyby.
12. The menu flyby (script 0x59) runs; occlusion fades follow its camera; no mover.
13. Arcade / Survival / Watch / Random: the stage starts and resets cleanly between rounds.
14. KO replay (`d2s_test` logs "replay record: hits .."): splat a fighter on the back wall
    between the posts (z < -9, a cable zone) a few seconds before the KO. In the replay the
    cable there is still at the frame before the hit, swings at the hit's frame and settles
    as in the fight; a cable kicked just before the replay's window is already swinging at
    its first frame. Slowed playback holds the pose (no second kick); holding rewind runs
    the swing backwards. Fish, animals, jellyfish and the mover swim on without a jump at
    the replay's start (no Init, as DOA2U). Tag: a tag throw's glass / shimmer fade shows in
    the replay at the same frames. No stage SEs in the replay (the core). After the replay
    the next round starts with the cables at rest; rollback does not double-advance.
15. Danger zone: a move that matches 0x105380 is stopped at r 5 (compare with DOA2U).

## Interaction rules and danger zones

A survey of DOA2U's code (gen stage reads and the decompiled stage switches) finds only
three shared functions with an Aquarium case:
* `SetupFloorAndWalls` 0x143B10, the ground;
* `GetStageSurfaceType` 0x14A4C0, surface 0;
* `QueryStageBoundaryAndDangerWalls` 0x105380, the move boundary.

**The danger zone: a move-dependent boundary.**
* Case 0x36 of 0x105380 uses one boundary set (`g_dwAquariumMoveBoundarySet` 0x440C38 ->
  `g_flAquariumMoveBoundaryPts` 0x440BB0, 17 points). The set is a **closed 16-gon of radius 5
  about the origin**.
* It applies to any `GetBoundaryMoveRequirementMatch` result 1-3, and does not depend on the level.
* The cross rule ((px - ax) * dz - (pz - az) * dx > 0) makes everything outside r 5 a hit
  (type 0x11). The centre is free.
* For those moves (the stage's special-move lists), the arena is effectively a circle of
  radius 5.
* Port: `case 0x36: *va = 0x440C38; *n = 1;` in `move_bounds_src`, run through DOA3's own
  0xAA8C0 (as Koku An).
* Check by hand against DOA2U with a move that matches.

No fall edges, no slip floors, no stage falls, no props.

The low walls (0x1A) use DOA2U's always-low splat. Map them to DOA3's low type and check
the splat animation by hand.

## Replays

**DOA2U** (Ghidra, DOA2.xbe, 2026-12-22):
* `Aquarium_ReplaySyncWallHits` 0x225A70 (first in `Aquarium_Update` 0x228AC0) is the
  stage's only replay code. In INTRO / FIGHT / KO it writes bits 0 / 1 of the recording
  record's +0x44 (`ReplayDataPtr`) = fighter 0 / 1 WallSplatState == 1. In REPLAY it forces
  WallSplatState 1 from the played record (`DAT_008a7edc` +0x44), so
  `Aquarium_UpdateWallHitsAndCables` 0x224EB0 kicks the cable again with a fresh `Random`
  (not the fight's swing) and plays the hit's record. Update then restores WallSplatState
  (`g_abAquariumNetSplatSave` 0xE3BA28; the replay's copy is `g_abAquariumReplaySplatSave`
  0xE3BA2C).
* No Aquarium function reads `GetStageTimeStep`, `Stage_IsReplayPlayback` 0x18E360,
  0x8A7BE1, 0x8A7ED4 or 0x8A7C92.
* StageWork +0x87 (raised at the replay's start by `ResetStageFrameFlags` 0x14C280) only
  stops the three SEs of 0x77ED40 in Update. `Aquarium_Init` 0x225B50 runs from
  `StageWorkReset` 0x14C4A0 alone (ResetStageData: a slot or stage change, 0x87AD3A). So in
  DOA2U's replay the fish, animals, jellyfish, mover and cables carry on from the KO, and
  the cables are kicked again on the replayed hits.
* The Tag glass fade (+0x48) is recomputed in the replay too: `Aquarium_UpdateAndDraw`
  0x2295F0 needs the partner flag 0x8A8C7C, GameState BATTLE (still true in REPLAY), both
  fighters shown and no cutscene.

**The port** (aquarium.c, 2026-12-22):
* The core saves `aq_replay(bytes, 0)` once a live frame, after the stage's draw and update
  (d2s_draw_current). It gives the played record back after `ReplayPlayFrame` 0x99D00
  (`aq_replay(bytes, 1)`), before that frame's draw.
* The record keeps the cables' pose, not the hits. Bytes 0-15: the 4 cables' {s0, s1} x
  32767 (int16). Bytes 16-19: the fade `s_fade` (float). Byte 20: 1 = written. Bytes
  21 / 22: the fighters' hit that frame (0, else 1 | (cable + 1) << 1 | (record - 0x1AA) << 4,
  DOA2U's +0x44 bits with the cable and record), kept for the test log only.
* In the replay `replay_apply` (each draw, after any Init) puts the played record's pose and
  fade in. `wall_hits` kicks nothing and `cables_update` does not run, so the cable stays at
  the recorded pose. This covers:
  * a swing from a hit before the replay window;
  * a hit and its kick in the same record;
  * a record played twice by the slowed replay;
  * a rewind.

  It goes beyond DOA2U, whose re-kick uses a new random swing and starts from the KO's
  pose (STAGE_IMPORT_GUIDE rule 10). The swing velocity is zeroed, so after the replay the
  swing carries on from the last pose.
* The replay's start: the core raises the round reset (d2s.c `replay_start`, after DOA2U's
  +0x87). `aq_draw` takes it but does not run `stage_init` while `d2s_replay()` is true, as
  DOA2U. The core's `se_reset` stands in for the SE stop. A new xpr still runs Init.
* Left as DOA2U: the ambient effects (fish, animals, jellyfish, mover, kelp, UV scroll,
  texture frames, shimmer) run on through the replay at one step a draw, whatever the
  replay's speed or direction. They are cosmetic and random, and recording them does not
  fit in 32 bytes. The occluder, school and animal fades are recomputed from the replay's
  camera each draw.
* Not done: interpolating the pose between records in slowed playback (the core gives one
  record). The record's hit codes are not played as sounds (stage SEs are off in replays,
  the core).
* The fish, actors, mover, jellyfish, kelp phases and cable swing are cosmetic and random.
  They must use a host RNG, not the guest's `Random`, so that they cannot shift the
  fight's random stream (rollback and replays).
* Rollback: keep the effect state host-side. A resimulated frame must not double-advance
  it, as for Koku An's snow; or save it with the stage.
* The flyby (menu scroll) uses variant 0 with the mover off. The occlusion fades still
  follow the camera there, as in DOA2U. The effects start from Init's state at each reel.

## The hang (rollback.494)

The stage hung a few seconds into a fight. The cause was a guest stack leak in the shared
`d2s_apply_fog` (no return address pushed for ApplyFog 0x180300; STAGE_IMPORT_GUIDE.md
section 18). The placements' three fog changes a frame moved the stack 12 bytes a frame
onto the shimmer's texture header. That corrupted the header (the broken shimmer, the
garbage texture bindings) and, through SetTexture's release, the guest heap's free list.
The guest allocator 0x18E2DE then looped forever. Found with a free-list check between the
frame's steps, then a hardware write watch on the broken link and on texture stage 0.
Fixed in d2s.c. Every 2U stage that sets fog shared the leak.

## The shimmer mask and the metal materials (rollback.494)

* **Shimmer.** DrawShimmerItems 0x27BE10 sets stage 1 to the item's mask texture (0x9A),
  colour SELECTARG1(CURRENT), alpha MODULATE(TFACTOR, CURRENT), ALPHAKILL on, clamp, TCI 0.
  The port drew stage 0 alone, so the ripple covered the whole dome. It now builds a
  second floor shader with oT1 = the vertex uv (`d2s_vsh_create_t1`: DOA2U's program 0x7AF4E0
  plus one `mov oT1, v9`, decl REG 9 FLOAT2) and sets the mask with
  `d2s_mirror_floor_mask`; `d2s_mirror_floor_end` resets ALPHAKILL and the address modes.
  The host combiners did not honour ALPHAKILL: they now discard a texel whose alpha is 0
  when TEXCTL0 bit 2 is set (xemu psh.c). That applies to DOA3's own draws too.
* **Refraction (the dome drew off-screen).** The dome 0x89 is a colour-stream object:
  DOA3 stream 2 (DOAU stream 1, stride 0x18, 81 vertices, 167 indices), no stream 0.
  `d2s_mirror_object` bound stream 0 (`obj+0x14`, here 0) with stride 0x20 for every
  object, so DOA3's 0x17F0C0 drew the dome from no vertex buffer: one small strip
  about five screen heights below the view. Now it binds stream 2 at stride 0x18 when
  stream 0 is empty (`d2s_obj_stride`), and the oT1 shader has a stride-0x18 variant
  (`d2s_vsh_create_t1(..., 0x18)`: v2 read as D3DCOLOR, the uv at +16). DOA2U's floor
  program reads only v0, so the declaration's offsets are all that change. Found by
  making the capture solid red (nothing showed) and logging the draw's screen range.
* **The ghost copy (2026-12-20).** With the mask on T1 the host takes q from the clip w
  (combiner t0_proj 2: s, t divided by SV_Position.w per pixel), but its vertex path
  still divided s and t by q per vertex as well (nv2a_pgraph_d3d11.c, the program
  path's T0 divide). The dome therefore sampled the frame at about uv / w: a blurred
  copy magnified about w times from the top-left corner, over the whole glass (the
  user's "the glass shimmer is completely incorrect"). Marker-0xAF draws now leave s
  and t undivided in both modes. Safari's 0x27BE10 items take the same path.
* **Metal.** The converter mapped DOA2U's SpecularityType (+0x68: bit 0 lighting, bit 1
  specular) to the wrong DOA3 modes. DOA3's 0x17E8F0 sets mode 0 = LIGHTING + SPECULAR,
  4 / 6 = LIGHTING, 2 = neither. doa2u_stage.c now maps lit + specular -> 0, lit -> 4,
  unlit -> 2. The struts got their specular sheen back. This changes every 2U stage:
  unlit objects are no longer lit, and specular materials now show highlights.

## Risks and open questions

1. **Dat size.** The full converted dat does not fit (above). The plan moves sections 2-19
   host-side, which needs the converter to drop sections from the LNK.
2. **The shimmer** needs the frame being drawn. The guest cannot sample it, so it must be
   a host post effect in the style of d3d8_post_glow.c. DOA2U draws it inside the stage's
   draw (placement entry 28), before the fighters, so it captures only the stage. The port
   must keep that order. Confirm it in a frame capture.
3. **Morph actors and the mover** need DOA2U's morph-block runtime (PrepareMorphBlockRuntime
   / ApplyMorphBlock), which DOA3 lacks. This is the largest single piece.
4. **Material presets.** Glass uses op presets 3 / 4 / 5 and texgen preset 1. Check that
   DOA3's `SetupDrawObjectTextures` presets match DOA2U's 0x7AFFC8 / 0x7B018C, or
   translate them per material.
5. **The UV scroll** rewrites vertex buffers in DOA2U. Prefer a texture transform, or a
   host-side VB copy.
6. **Category** (settled, rollback.490): both lists. DOA2U's FUN_001357A0 offers rows 0-20 for singles and 16-20 for Tag / Team, and row 0x11 is in both spans.
7. **Automatic modes**: whether DOA2U's Arcade / Survival / Watch lists include 0x36 is
   not determined.
8. Work memory: about 0x32000 bytes (path groups alone 0x2D600). Allocate it host-side,
   not in the guest's 0x40000 stage work area.

## Plan (ordered)

1. Shared core:
   * replayer forms (XORPS, B8 / A3);
   * section count (20) and host-side sections;
   * D2S_COUNT 2 -> 3;
   * `move_bounds_src` case 0x36.
2. Files, id, file row; converter run; check that the converted dat fits the 1 MB dat region (rollback.485) and
   that the ground replays (163 x 163, 65 walls).
3. Stage Select in the Tag list, flyby 0x59, reverb, lights, both fogs. Static placements
   only (modes 0-5, blend, occlusion fades).
4. Texture-frame animation, UV scroll, kelp, jellyfish, cables and wall sounds. The last
   needs a multi-record SE choice and emitter positions in the d2s SE layer.
5. Fish path groups.
6. The morph runtime, then the actors and the path mover.
7. The host shimmer post effect and the depth-only occluder.
8. Glass materials and texgen checks; the Tag fade.
9. Danger-zone hand check; Random and automatic modes; replay / rollback checks.

Effort: larger than Koku An's effects without its fall. I estimate 5-7 working sessions:
* 1 for the shared core and ground;
* 1 for select, static draw and fog;
* 1 for the small effects;
* 1-2 for the fish and morph actors;
* 1 for the shimmer;
* 1 for checks.

## Shared-function notes for the coordinator

* **replay_ground** (doa2u_stage.c) has to handle two more forms:
  * `XORPS xmm,xmm` as a zero store source (0F 57 C0);
  * `MOV EAX,imm32` (B8) followed by `MOV [moffs32],EAX` (A3).

  0x1438B0 uses both. Other stages' setup cases may too.
* **Converter sections.** The `at[8]` / `out_src[8]` arrays must grow to 20 sections. It
  would be better to support "host-only" sections that are kept out of the LNK dat.
* **The 0x48000 limit is physical.** DOA3 0x8AA50 / loop 0x8AAA0 allocates 0x88000 per
  slot: dat at `[0x5A0D74 + slot*12]` (0x48000), stage work at `[0x5A0D78 + slot*12]` =
  dat + 0x48000 (0x40000). `LoadStageFiles` 0x86120 has no cap, so an over-size dat
  overwrites the slot's work area, and `ProcessStagePreloadStep` 0x840D0 truncates it.
  This answers the guide's open question in section 5 for Great Wall, Aerial Gardens,
  Danger Zone, Suspension Bridge, Ray House and Safari too.
* **The guide's "14 rows" at 0x6E22A4 is not right.** The table's first bytes are {start,
  count} per mode, read by `SetupSelectionIDArraySpan` 0x1354A0: singles rows 0-15, Tag
  rows 16-20, then Random (0x15). `GetStageIDFromEntrySolo` 0x135510 reads +0xD + area.
* **Random pools.** `GetRandomStageBattleRecord` 0xC4460 uses Tag 0x692BC8 (0x09, 0x37,
  0x38, 0x33, 0x36) and singles 0x692BD0 (21 stages, the Tag five included).
* **0x105380** case 0x36: one set at 0x440C38 for match levels 1-3 (above).
* **The SE layer** (`se_tables_load`, d2s.c) has one `splat_rec`. Aquarium needs three
  records chosen by the hit's position, and positioned emitters (0x371 at the hit point).
* **The shimmer** (FUN_0027AED0 create, 0x27ADC0 step, 0x27B070 capture, 0x27BE10 draw,
  pixel shader 0x7AF5D8) is shared in DOA2U with CutsceneDesert, CutsceneTruck, 0x1F0F40,
  0x23A790 and 0x2490F0. I left these unnamed. One host implementation would serve every
  stage that uses it.
* **The morph runtime** (PrepareMorphBlockRuntime / ApplyMorphBlock) is needed by any
  stage with animated creatures.
* **Texture-frame animation** (FUN_00286330) and VB UV scroll (FUN_00286620) are generic
  DOA2U helpers. Others will want them in d2s.c.
* **D2S_COUNT / D2S_AREAS**: Aquarium has one area, but the stage count must grow.
* **Footsteps**: `GetStageSurfaceType` 0x14A4C0 returns 0 for 0x36, so there is nothing to port.

## Tag jump-in (rollback.492)

DOA2U's Tag jump-in row for this stage (`g_abTagJumpInRows` 0x6AD790, stage 0x36): radius
7.8, 14 points at 0x6AD6B0. In a Tag fight, the incoming fighter jumps in from the point nearest
DOA3's aim. The core copies the row into DOA3's table under the stage's DOA3 id
(`tag_jumpins`, d2s.c; STAGE_IMPORT_GUIDE.md 27.1). Before this the jump-in used DOA3's
wall fallback: 0.6 outside the nearest wall, at floor + 3.

## Offscreen buffers and bloom (2026-12-23)

The rule for every stage is STAGE_IMPORT_GUIDE.md section 29. On this stage:

* **Offscreen buffers** (Xbox size x Reflection resolution):
  * The dome's shimmer target, 360 x 480 (params 0x77EE68).
* **Bloom**: none in DOA2U.
