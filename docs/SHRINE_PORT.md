# Shrine (DOA2 Ultimate) as a DOA3 stage: research notes and port spec

Follows [STAGE_IMPORT_GUIDE.md](STAGE_IMPORT_GUIDE.md) and the shape of
[KOKUAN_PORT.md](KOKUAN_PORT.md) (the multi-area precedent) and
[RAYHOUSE_PORT.md](RAYHOUSE_PORT.md). This is a research-complete port spec; nothing is
implemented yet. The Shrine-specific DOA2U functions and tables named here are renamed and
commented in the DOA2.xbe Ghidra project (`Shrine_*`, `g_..Shrine..`); the plate comments
end with "doa3-recomp: <plan>". Shared functions (0x105380, 0x143B10, 0x108200,
HandleStageFallThrowMoves 0x10EBE0, ...) were not renamed; what Shrine adds to them is in
section 8.

Shrine is a Japanese shrine at night on a hill: a stone plaza at the top (area 0), a
long straight stone stair (area 1) and a plaza at the bottom by a river (area 2). A
fighter knocked through the opening at the head of the stair tumbles all the way down
and the fight carries on at the bottom. The stage code adds fireworks over the river,
lanterns with flickering light, four hanging ropes / cloths, four loose objects on the
top plaza that fighters knock about, dust, a water surface with a reflection pass, and a
glow pass.

**DOA3 has no Shrine.** DOA3's stages (name list 0x22CB80) are Aqua Palace, Beach, Tao,
Snow, Azuchi (lower / upper / courtyard), Lorelei, X Octagon, Lost World, Pancratium,
Danger Zone, DOATEC HK, Iron Hell, Forest and Ice Cave. None is at this location. The
nearest in kind are Azuchi (Japanese, three tiers) and Forest (night, outdoor). So the
whole stage is new to DOA3; nothing is "added" on top of a DOA3 original.

## Status

**Ported (2026-12-09), compile-checked, not yet tested in a fight.** `shr_boot` returns 1.
The stage is DOA3 id 0x59, `D2S_SHRINE` (11), Stage Select row 0x1A, singles list, dip
switch `DIP_SHRINE_STAGE`. Code: `doa3/src/game/recomp/shrine.c` (prefix `shr_`).

| Step | State | Where |
|---|---|---|
| 1 Files, T: names, id 0x59, file row | done (core) | d2s.c, doa2u_stage.c |
| 2 Ground, walls, floors: 3 areas + the other ground, 9-section dat | **done**: `k_stage` row (areas 0x141A40 / 0x141BC0 / 0x141CA0, the other ground as area slot 3 / LNK 8; out_src {-1, -2, -3, 3, 4, 5, 6, 7, -4}); area 1's height scale 128 is the core's per-area scale | doa2u_stage.c |
| 3 Stage Select row (singles), art, flyby; reverb; lights, fog | done (core rows; one room per stage: `area_rooms` 0) | d2s.c |
| 4 Sound: env_FC.wva + 59 records / 178 emitters | done by the core (bank up to 0xC0000, 64 records, 192 emitters); the stage-move SEs in shrine.c | d2s.c, shrine.c |
| 5 Stage code: the effect inventory (section 4) | **partly**: see the "Port" column of section 4 | shrine.c |
| 6 Props | none (DOA2U has none) | |
| 7 Wall breaks | none | |
| 8 Danger zones / transitions | **done** on the rollback.487 tier core: 0x21 -> 0xE, DOA3's DetectStageFall, the immediate stair switch (TID 1), the fall aimed at the stair foot, floor 7 -> area 2; **the move-bounds line 0x440A70 needs a core row** (Core changes needed) | shrine.c, d2s_tiers.c |
| 9 Replays | done: the stage-move flags and the generator per frame (`shr_replay`); the area is the core's | shrine.c |
| 10 Online | off (as the other imported stages) | |

### The stair: what DOA3 can and cannot do

**DOA3 has no stair tumble motions.** DOA2U's tumble moves 0x234-0x23A (common move table
0x6AFBE0 + (id - 0x1E) x 0x10) use motions 0x22BC-0x22C2. DOA3's common move table
(0x2C94E0, moves 0x401E-0x42B0) ends at motion 0x2285; no DOA3 move uses 0x22BC-0x22C2,
and where both games have a stage-fall motion the ids agree (0x6A81F8 vs 0x2D3CB0). So
the tumble cannot be played. The port uses DOA3's own stage fall and DOA2U's data:

1. Area 0 -> 1: the 0x21 opening is DOA3's 0xE pass-through, past it floor 15 -> 8, so
   DOA3's DetectStageFall 0xA77B0 starts the fall. `D2STiers.stair_tids` bit 1 makes the
   switch immediate (DOA2U 0x108200 cases 0 / 1 on a stair TID), `next_area` gives 0 -> 1
   (TID 1), 1 -> 2 (TID 2), 2 -> 0 (TID 0), as GetNextTransitionID 0x1441B0.
2. The landing (`shr_landing`, after 0xA1F00, once at the switch): DOA2U's tumble ends
   where the slope meets floor 7; the port finds the first floor-7 point straight down the
   stair (+z) from the faller (`doa2u_stage_floor_type`, DOA2U's own floor values), adds
   0x1027B0's 1.6 (DOA2.xbe 0x4145D4), and aims the stage-fall flight that
   StartStageFallFlight 0xA1D70 just set there (its vertical momentum and DOA3's gravity
   0.006 kept; the z speed set so it lands at the foot; x speed 0). The arc stays over the
   stair: it has fallen 0.6 where the stair has fallen 4.
3. Area 1 -> 2 (`stair_frame`, fight frames only): when nobody is in a stage fall, the
   faller is over DOA2U floor 6 / 7 and the other fighter is too or is inside area 2's
   ground, area 2 is set (`d2s_set_area`), and a fighter still more than 1.0 above its new
   ground gets BeginAirborneStageFall (DOA3 0xA92C0), as 0x108200's switch does. This is
   DOA2U's landing-handler rule (0x106480: STUNNED_UNHOLDABLE landing on floor 7) and
   HandleStageFallThrowMoves' both-fighters rule; a fighter left standing on the stair
   keeps area 1 (a full ground with its walls) until both are down.
4. The other fighter: DOA3's 0xA6F80 jumps at once toward the faller's landing (the
   foot). DOA2U waits on a stair TID until the tumbler is 9.0 (0x6E27E8, Shrine TID 1)
   from floor 7. The wait needs a core hook (Core changes needed, 2).
5. While area 1 is loaded its grid starts at z -29.75; the plaza behind it answers from
   area 0's converted grid (`shr_height`, the 0xDBE20 override), so the other fighter
   stands on the plaza until it jumps (DOA2U answers ref + 10000 there).
6. Rounds start in area 0 (the core: DOA3's 0x76DD0, guide 0.1). Fall damage stays DOA3's
   20 (= DOA2U's 0x14). No anchors, no scripted shots (DOA3's state 6).

### Core changes needed

1. **Move bounds (d2s.c, `move_bounds_src`)**: DOA2U 0x105380's Shrine case (TransitionID
   0 only, any GetBoundaryMoveRequirementMatch level, one set) has no row. Add:
   ```c
   case 0x32: if (area == 0) { *va = 0x440A70u; *n = 1u; } break;   /* Shrine: the line under the roof's front (-6.5, -30.7)-(6.5, -30.7), area 0, any match (SHRINE_PORT.md 5 (g)) */
   ```
2. **The other fighter's jump on a stair TID (recomp_manual.c `sub_000A6F80`, d2s.h
   `D2STiers`)**: DOA2U's StartStageTransitionJump 0x1027B0 does not jump on a stair
   transition until the tumbler is `reach` (FUN_00144EA0: 9.0 for Shrine TID 1) from
   floor 7. Add to `D2STiers` a field `int (*jump_hold)(int jumper);` and at the top of
   the `sub_000A6F80` override:
   ```c
   { int s = d2s_current(); const D2STiers *t = s >= 0 ? d2s_tiers_get(s) : NULL;   /* a getter over s_t[] in d2s_tiers.c */
     if (t && t->jump_hold && t->jump_hold((int)(MEM8(0x59301Cu) & 1u) ^ 1)) return; }
   ```
   shrine.c would then give `shr_jump_hold` (1 while the faller is in its stage fall and
   more than 9.0 from its landing). Without it DOA3's jump runs at once toward the foot
   (the same end point).
3. None other: the sound limits, the bank size, the per-area height scale, D2S_AREAS and
   the Stage Select variant array were already raised in the core.

## 1. Identity

| | |
|---|---|
| STAGE_ID | `STAGE_ID_SHRINE` **0x32** ("THE SHRINE", string 0x415538); three areas (SubStageID 0 / 1 / 2), TransitionID 0 -> 1 -> 2 |
| Files | `StageFileIDs` 0x693C30: 730 / 731 = datahdd.afs entries **192 / 193**: `stage_FC.xpr` 5,179,392 bytes, `sFC_dat.bin` 173,696 bytes |
| Ambience bank | `GetVoiceBankFileId` mode 1, 0x693D90[0x32] = file 1377 = `env_FC.wva` (datahdd.afs 403), **522,184 bytes**: over the 0x36000 stage bank, needs the bigger bank (shared core, ISLAND_PORT / RAYHOUSE_PORT) |
| Callbacks | `StageDrawFuncTables[0x32]` (0x6E2F78 + 0x32 * 0xC) -> 0x6FA018: `Shrine_Init` 0x1A2B10, `Shrine_UpdateAndDraw` 0x1A2CC0, `Shrine_Lifecycle` 0x19C840 (message 1 -> `Shrine_Load` 0x19C6B0, message 2 -> `Shrine_Unload` 0x19C7F0) |
| Code | 0x194DB0-0x1A2EDF: 137 functions, about 47 KB of call tree under the three callbacks |
| Ground setups | `SetupFloorAndWalls` 0x143B10 case 0x32, by SubStageID: `Shrine_InitGroundTop` 0x141A40, `Shrine_InitGroundStairs` 0x141BC0, `Shrine_InitGroundBottom` 0x141CA0 |
| Props | none (0x6E3360[0x32] = 0, 0x6E3480[0x32] = 0) |
| Footsteps | `GetStageSurfaceType` 0x14A4C0 returns `StageProps_Count2` 0x19AA00 (returns 2): surface 2 everywhere, all areas |
| Reverb | 0x6E3128: rooms 79 / 153 (translate through `doa2u_room`) |
| Flyby | 0x63FC90 -> list 0x63FC64, 1 entry |
| Stage SE row | 0x7AD248 + 0x32 * 12 = {15, 21, 21}: records 0x7AD138[21..22) = **270-328 (59)**, emitters 0x7AD1C0[21..22) = **496-673 (178)** |
| Companion stage | 0xFF (none) |
| Fog | 0x6C9318 + 0x32 * 0x20: mode 1, alpha 255, colour (25, 21, 9), start 5.896, end 540.5 |
| Online | `Net_*` stage-state sync in 0x1A2120 / 0x1A21F0: offline only in the port |

### The dat (sFC_dat.bin, 8 sections)

| Section | Offset | Holds | Port |
|---|---|---|---|
| 0 | 0x20 | area 0's ground (sub 0: grid at +0x38, wall vertices, wall defs) **and** the other ground (sub 3: grid at 0xA680, OtherData) | converted (area 0); the other ground converted as its own section, not handed to DOA3 (below) |
| 1 | 0xB5DC | area 1's ground (the stairs) | converted, with the height scale kept |
| 2 | 0xF758 | area 2's ground (the bottom plaza) | converted |
| 3 | 0x19ED4 | 4 bytes, 0x6A5 | as is (use unknown) |
| 4 | 0x19ED8 | 9,616 bytes, floats + offsets | as is (use unknown) |
| 5 | 0x1C468 | 27,216 bytes | as is (use unknown) |
| 6 | 0x22EB8 | 23,828 bytes (-1 / 0xA4E0 / ...) | as is (use unknown) |
| 7 | 0x28BCC | "PVX" occluder volumes: read by the camera fades `Shrine_ProcessCameraFades` 0x19F520 through `StageDataAddresses[slot][0] + 0x1C` (the section table's 8th entry) | as is, **at index 7** |

The stage code finds section 7 by its index, so the converted dat must keep sections
0-7 in order: `out_src` = {-1 (area 0), -2 (area 1), -3 (area 2), 3, 4, 5, 6, 7}, and the
other ground, if kept, after them (section 8). Sections 3-6 were not traced to a reader
in the Shrine code range; keep them in place. The dat fits the 1 MB stage dat region
(rollback.485).

## 2. Stage Select and reachability

| Path | DOA2U | Port |
|---|---|---|
| Stage Select | DOA2U select table 0x6E22A4 **row 11** (name sprite 0x50046, preview 0x50014). Row 11 is in span 2 {0, 21} only (singles), not span 1 {16, 5} (Tag / Team), per `FUN_001357A0` | **singles only.** Add a singles row (built by 0xCD620). It is a third imported singles stage after Yozakura / Koku An: the per-position variant array 0x9B79C0 is 16 bytes, so a position >= 0x10 reads garbage (STAGE_SELECTION_AND_REPLAY.md); fix that in the shared core first |
| Random (singles) | pool 0x692BD0 includes 0x32 | add to DOA3's singles Random (0xD4310 over the shown list does this once it is listed) and to the rematch table 0x3034D0 if imported stages go there |
| Random (Tag) | `RandomTagStages` 0x692BC8 = {9, 0x37, 0x38, 0x33, 0x36}: **not** Shrine | not in DOA3's Tag list (0xD8470) or 0x3034B8 |
| Story | no story fixes Shrine (`StoryModeDefs` 0x692658, ids 0-14, StageID at +6 + k * 12); the filler pool 0x692BA4 (20 ids) includes 0x32, so it appears as a filler | optional: DOA3's Story pools do not take imported stages yet (shared) |
| Survival / Time Attack | Survival is always Danger Zone; other automatic pools as Random | as the other imported stages |
| Areas 1 and 2 | **reached only by falling**: every fight starts in area 0 (`SetupFloorAndWalls` with SubStageID 0 at stage load), except a round that starts while the stair tumble is running (next round in area 2, section 5) and later rounds of a fight that ended in area 2 (the area is kept) | the same: the select row always loads area 0 |

During the select-screen flyby the stage runs as a fight would, with these flags (0x19F860):
every visibility flag 0xE24EA0-0xE24EA8 on, no camera fades (19F520 skips main menu,
title and attract), no fireworks launches outside a battle state.

## 3. Grounds, walls and floors

Wall definitions are 8 bytes {u16 v0, u16 v1, u16 angle, u8 type, u8}; vertices are 12
bytes (x, y, z). Heights below are the ground formula's (cell >> 0 & 0xFFF) / scale +
ref y + 1. Wall heights are vertex y minus the ground there (`QueryWallForRange`
0x1473E0).

### Area 0: the top plaza (`Shrine_InitGroundTop` 0x141A40)

| | |
|---|---|
| Grid | ref y 15.05, **scale 1024**, x -16..17, z -50.25..-12.75, 133 x 151 cells; dat section 0, sub 0 (grid 0x38) |
| Floor values | 0 (2,330 cells: the plaza x +-5.5, z -37.75..-24.5, narrowing to x +-2.5 at the stair head), 15 (the rest) |
| Heights | 16.05-16.16 |
| Walls | 120 |

| Type | Count | Where | DOA2U rule | DOA3 |
|---|---|---|---|---|
| 0x17 | 77 | balustrades at x +-5.9, z -25.7 and z -37.8; 1.6-2.2 tall | low only under 1.2 (IsLowWallSplat 0x1062E0) | **CUT** (all full in practice -> 10) |
| 0x1A | 7 | low corner posts at the stair head | always low | 0x14 |
| 0x12 | 6 | round the stair head; their vertices are 0.55 **below** the ground | splat | 10 (0xA), as Biolab / Burai Zenin |
| **0x21** | **1** | (-2.04, -23.67)-(1.95, -23.67): **the stair head** | not a splat type; ClassifyWallSplatOnWallHit 0x103E30 treats 0x21 with 0x16 (with FUN_00102DA0: WallSplatState 3, pass-through), and the landing test FUN_000F3800 keeps the fall going on 0x21 / 0x16 | **0xE** (DOA3's pass-through), as Koku An's 0x16 |
| 0x1F | 6 | at z -37.7 (the back), 1.0-1.5 tall | low under 1.2 | **CUT** (0x14 / 10) |
| 0xFE | 23 | outer bound | | 0xFE |

Floor mapping: 0 -> 0, **15 -> 8** (DOA3's danger floor for its own fall probes, as Koku
An).

**The other ground** (OtherData 0xE0D668, set by the same function): ref 19.15 (top at
y 20.15, about 4 above the plaza), x -6.75..6.75, z -38.75..-30.25, 55 x 35 cells,
values 10 / 13 / 14 / 15, 4 walls of types 0xD / 0xE; dat section 0, sub 3 (grid 0xA680).
It covers the back of the plaza from z -30.25, and the move-bounds line (section 5) runs
across the plaza at z -30.7, so it is probably the shrine roof over the back of the
plaza. Its reader is not identified (the same open question as Biolab's and Yozakura's
other grounds). Convert it as its own section and do not hand it to DOA3.

### Area 1: the stairs (`Shrine_InitGroundStairs` 0x141BC0)

| | |
|---|---|
| Grid | ref y -0.491, **scale 128**, x -7.75..7.75, z -29.75..2.5, 63 x 130 cells; dat section 1 |
| Floor values | 0 (1,620: the stair, x +-2.45, from z -27.6 (y 16.08) down to z -7.78 (y 2.78), the landing to z -4.8 (y 1.01)); **6** (36: a line at z ~-4.75, x -2.5..2); **7** (1,783: the whole band z > -4.8, the stair foot and beyond); 15 (the rest) |
| Heights | 0.509-16.07 |
| Walls | 18: 0x10 x 10 (the stair sides at x +-2.45 and the landing; wall, no splat) -> **8**; 0xFE x 8 |

**The height scale.** The cell holds 12 bits of height (0..4095). At 1/1024 that is 0..4
units; the stair drops 15.6, so DOA2U stores it at 1/128 (0..32). DOA3's ground readers
hardwire 1/1024: the float constant MEMF(0x2511BC) in 0xDBE20, 0xDBFF0 / 0xDC005 and
0xDC0E0 / 0xDC12A (27 uses in recomp_0003.c). 0x2511BC is also read by sub_00082220,
which is not a ground reader, and combat_debug.c reads it. The converter's own
`ground_y` (doa2u_stage.c) also divides by 1024.0f and the replayer drops the scale.

The fix (shared core, all three pieces):

1. keep `HeightScaleFactor` (v[1] of the ground block) per area in D2SGround and in
   `ground_y` / `replay_ground`;
2. a host float, `d2s_ground_scale_inv`, 1/1024 by default and set by `d2s_set_area`;
3. a gen edit: the three ground readers read that float in place of MEMF(0x2511BC)
   (only those uses; leave sub_00082220's).

Rescaling the grid to 1/1024 is not possible (it would overflow 12 bits), and splitting
the stair over several areas would change the transition logic.

Floor mapping: 0 -> 0, 15 -> 8; **6 and 7 -> 0 for DOA3** (DOA3's floor 6 is water /
snow and 7 a damage floor). The stage module reads DOA2U's own values for the stair
logic from `doa2u_stage_floor_type` (s_floor2u, already kept per area).

### Area 2: the bottom plaza (`Shrine_InitGroundBottom` 0x141CA0)

| | |
|---|---|
| Grid | ref y -0.741, scale 1024, x -17.5..17.5, z -16.25..20, 141 x 146 cells; dat section 2 |
| Floor values | 0 (2,377: x +-6, z -5.25..~8), 15 |
| Heights | 0.49-0.55 |
| Walls | 84 |

| Type | Count | Where | DOA3 |
|---|---|---|---|
| 0x10 | 1 | (-2.28, -5.26)-(2.32, -5.24): the stair foot, height 0 | 8 |
| 0x17 | 37 | 1.4-1.7 tall | CUT (all full -> 10) |
| 0x1A | 16 | low posts | 0x14 |
| 0x1F | 3 | at z 8.91 (the river side), ~1.05 tall | CUT (all low -> 0x14) |
| 0xFE | 27 | outer bound | 0xFE |

Floor mapping: 0 -> 0, 15 -> 8. Area 2 has no pass-through and no fall: GetNextTransitionID
gives 2 -> 0, but nothing in area 2 can start it.

`IsFullWallSplatType` 0xAB240's default (any id over 0x4D): 0x14 / 0x15 low, every other
type full. The mapped types (0xA, 0x14, 8, 0xE) all behave as intended there.

### AreaDef sketch (doa2u_stage.c)

```
area 0 {0x141A40, section 0 block 0, walls {0x17 CUT, 0x1A->0x14, 0x12->0xA, 0x21->0xE, 0x1F CUT}, floors {15->8}}
area 1 {0x141BC0, section 1 block 0, walls {0x10->8}, floors {6->0, 7->0, 15->8}, scale 128}
area 2 {0x141CA0, section 2 block 0, walls {0x10->8, 0x17 CUT, 0x1A->0x14, 0x1F CUT}, floors {15->8}}
out_src {-1, -2, -3, 3, 4, 5, 6, 7} (+ the other ground)
```

## 4. Effect inventory

`Shrine_UpdateAndDraw` 0x1A2CC0, per frame: the stage matrix (world + (0, 1, 0), into
0xE248C0), then in this order:

| # | Effect | DOA2U | Tables / state | When | DOA3 plan |
|---|---|---|---|---|---|
| 1 | Replay / net apply; stage-move SE flags | `Shrine_ApplyReplayState` 0x1A2120: in play, 0xE24E98[f] = FUN_001021E0(0xDF3A78[f]); in a replay, `Shrine_UnpackReplayState` 0x19AA10 from ReplayData+0x44; then `Shrine_TrackStageMoveSEs` 0x19C460 | 0xE24E98, 0xE2486C / 0xE24EAC | every frame | shrine.c (section 6) |
| 2 | Reset on stage / replay start; visibility flags; water fade | `Shrine_ResetStageState` 0x19F860: on reset (slot +0x87, replay start, INTRO / REPLAY change) 0x199E20, clear the puff pools 0xE248A0 (0x60 x 0x34) / 0xE248A8 (0x20 x 0x2C), 0x1997A0, 0x198C70, 0x1952B0, 0x19E680 x 8, 0x198360; replay reset stops SE 0x29C, 0x291-0x299 | visibility 0xE24EA0-0xE24EA8 (flyby all on; EA1 = SubStage != 2; EA3 = SubStage != 0; area 0: EA5 off, EA6 / EA7 by camera z < -30; EA8 water: areas 1 / 2 by camera yaw 0x4000..0xF555); water fade 0xE24E78 (+-0.05 a frame, area 2, FUN_00116AC0 >= 0x259, yaw) | every frame | shrine.c; the visibility flags drive every draw list below |
| 3 | Lantern / light flicker | `Shrine_ApplyLightFlicker` 0x199D80, 0x1999F0; Save / LoadActiveLights 0xE24700, light rows 0x6FCFB8 (0x50 each), ApplyActiveLight 2.. | random flicker 0xE25A28 = 0.95..1.0 (set in 0x19C8F0) | every frame | d2s lights, host RNG |
| 4 | Camera / occluder fades | `Shrine_ProcessCameraFades` 0x19F520: 27 entries `g_abShrineFadeTable` 0x6FA02C-0x6FA1DB, 16 bytes each {float alpha (1.0 at rest; the draw lists read it), float, u8 kind, u8, u16, u16 index, u8 area flags}; occluders from dat section 7 (PVX); FUN_0014B4D0 / 0x14B5E0 against the fighters' eye lines and the near plane | camera state 6 sets all to 1; none in main menu / title / attract | every frame | shrine.c; reads section 7 |
| 5 | Stage SEs | `Shrine_ProcessStageSEs` 0x19FB80 (not frozen) + 0x19C8F0: at reset stops the 0x68 SEs at 0x6FD0F0 and FUN_0026A6E0 on 0x6FD290 (0x21); plays 4 kinds from 0x6F9FF8 {record, se} at fighter positions (0x291 spans 0x291-0x296); area 0: FUN_0026A6E0(1, 0x13F) when the previous SubStage != 0; record 0x143 at the bone of fighters with 0xE24E98 set | SE row {15, 21, 21} | fight | d2s SE interpreter (needs the limits raised) |
| 6 | Water surface | `Shrine_ProcessWaterSurface` 0x19C8F0: when water is visible, 0x194F40 random drops + ProcessSurfaceSimWaves + WriteSurfaceSimNormals; object 0x5D; cells built at load (0x194DB0, BuildSurfaceSimCells); init 0x1A2A40 | also sets the flicker 0xE25A28 | when visible | the shared surface-sim port (Island / Aquarium) |
| 7 | Lit lanterns and scenery | 0x1A1310: 2 entries 0x6FA1DC and 154 entries 0x6FA1E8, 6 bytes {u16 object, u16 fade index (0x7F none), u8 kind (1: fade-table alpha; 2 / 3: flicker 0x6FA0CC / 0x6FA0DC x 0x6FA0BC), u8 visibility flag}; then SaveActiveLights 0xE24D08, FUN_00116F20 lights 0x6FCEF8 / 0x6FCF48, 0x19CB20 | | every frame | shrine.c draw list |
| 8 | Static scenery draws | 0x19CEB0 / 0x19C990, 0x1A2980 (bodies, row 14), 0x19D1A0, 0x19D290 (SetBlendFunc), 0x19AED0 | visibility flags | every frame | shrine.c draw lists |
| 9 | Dust on the stairs | 0x19F040 (area 1 only, not frozen): bone strikes while STRIKE / JUMPING_STRIKE / THROWING / HOLDING / STUNNED_UNHOLDABLE / THROWN / HELD / GROUND_STOMP, 1 in 5, spawns 0x19EDB0 at 0.25 / 0.5 / 0.75 along the bone; else bone speed > 0.3, 1 in 7 -> 0x19EDB0 + 0x19A7E0 | puffs 0xE248A0 | fight | shrine.c (the Koku An stage-particle style pool) |
| 10 | Puffs and debris | `Shrine_ProcessDustPuffs` 0x19A180 (96 puffs 0xE248A0); 0x19F3D0 (32 bouncing debris 0xE248A8, clamped to x +-3, spawns 0x19EDB0); 0x19A7E0 (dust 0x6FD0E8); `Shrine_DrawDustPuffs` 0x19A970 (DrawObjectEx 0x100) | 0x199F60 keeps a 10-frame history of 7 bones per fighter (bone list 0x6FD0D8) with ground contact (SampleHeight + 0.35) at 0xE24F20 | not frozen | shrine.c |
| 11 | Fireworks: launch | `Shrine_SelectFireworkLaunch` 0x19EC60: 2 launch timers 0xE24F00 / 0xE24F04 by camera yaw; a Kasumi / Ayane win pose sets 0xE24F18 = 1. `Shrine_LaunchFirework` 0x199610: 8 slots of 0x8B4 bytes at 0xE25A24 (life 300), launch points 0x6FB61C (x, y, z x 3), 0x199510 picks the type, 0x1987C0, launch SE 0x198450 | `UpdateFireworkType` 0x197D20 (at Init): type 4 by default; 50 %: type 0 if P1 is Kasumi, 1 if Ayane | fight, win pose | shrine.c, host RNG |
| 12 | Fireworks: shells and draw | `Shrine_ProcessFireworks` 0x1A1550 (spawner 0x19E0C0, 8 shell kinds 0x195630 / 0x195990 / 0x195CE0 / 0x196390 / 0x196DE0 / 0x197790 / 0x197D80 / 0x19D550; SEs 0x1985C0; 0x198570 / 0x198730 / 0x1989A0 / 0x198AC0 / 0x198CE0 / 0x198E50 / 0x19E430 / 0x19E6F0); per-kind update `Shrine_ProcessFireworkShells` 0x19E2A0 (0x195BD0, 0x1960C0, 0x1965D0, 0x1979C0, 0x198050, 0x19D7B0, 0x19DB60); draw 0x1A20D0 -> 0x199750 (stencil), `Shrine_DrawFireworks` 0x19E340 (0x195840 / 0x196230 / 0x196C80 / 0x197BC0 / 0x198240 / 0x19D9A0 / 0x19DF10: point / line sprites, D3D line widths), 0x1A1C90 (0x199060 / 0x199210 / 0x1992D0 / 0x19EAA0, tables 0x6FCCE8 / 0x6FCE78); SE emitter positions 0x1983B0 (0x6FC9F4) | | not frozen | **the largest piece**: about 30 functions of custom vertex draws; shrine.c with a host draw path |
| 13 | Hanging ropes / cloths | `Shrine_ProcessRopes` 0x19B220: 4 verlet strands, table 0x6FD510 (0xAC each), steps by g_flStageFrameStep (forward and reverse); vertex buffers 0x19B590; init 0x19FDF0; impulse 0x19B120; `Shrine_DrawRopes` 0x19FEB0 (MirrorMatrixTranslation). Fighters' bones push them; a wall event (`Shrine_HandleWallEvent` 0x19ABA0, age < 10) pushes them at the splatted fighter's root | wall-event slots 0xE25E9C (fighter) / 0xE25EA4 (age 1..255, aged in 0x1A2120) | not frozen | shrine.c; the wall-event trigger from DOA3's splat / slam (rows 3, 7) |
| 14 | Four loose objects on the top plaza | `Shrine_ProcessLooseBodies` 0x1A2510 (via 0x1A2980): off under g_bSuppressStageCollision and in menus; in a replay restores their states 0xE25EAC-0xE25EB8 -> 0xE24914 / 0xE24A10 / 0xE24B0C / 0xE24C08 (0xFC apart) and 0x1A2440; steps 0x1A0100, 0x1A02B0 (ground SampleHeight; SEs 0x146 / emitter 0x29F, 0x144 / 0x29D), 0x1A0AB0 (fighter contact), 0x1A1020 (walls, FindNearestWallForFighter), 0x19B7A0; draw 0x19BDE0 / 0x19C020 while 0xE24EA1, own light rows 0x6FD038 / 0x6FD088; init 0x1A2290 | starts `g_flShrineBodyStarts` 0x6FD858 (0x1C each): (2.2, 15.06, -28.5), (2.5, 15.123, -34), (-2.2, 15.043, -28.5), (-2.5, 15.133, -34), y + 1.49932 | fight | shrine.c (stage-side physics, sampling the area-0 ground through d2s_ground_height and the converted walls) |
| 15 | Water reflection pass | extra effect 1 = 0x1A2A20 -> `Shrine_DrawWater` 0x1A28A0: DOA2U's river pass 0x278390 / 0x278720 on object 0x5D, plane y -2.0, alpha 0.4 x 0xE24E78, params (-73, 18, -30, 2.5), callbacks 0x1A25B0 / 0x194FD0 / 0x195010 | only when water is visible or SubStage != 0 | every frame | `d2s_mirror_water` (rule: 2U reflections via d2s_mirror.c) |
| 16 | Late fade objects | extra effect 3 = 0x19C870 -> 0x19A760 / 0x19AFF0 (tables 0x6FA02C / 0x6FD50C) | | every frame | shrine.c |
| 17 | Glow | extra effect 5 = 0x19C890 -> SetStageGlowParams 0x2761C0 / ApplyStageGlow 0x276830; Init: StageSlot_InitDownsampleTarget {5, 5, 0.1, 1.0}; Load: StageSlot_CreatePostFxShaders, SetXPRObjectRenderFlags on objects 0x12, 0x13, 0x15, 0x19ABF0 (vertex buffers, tables 0x6FD314 / 0x6FD46C); Unload: Release + FUN_00278700 | | every frame | `d3d8_post_glow` (as Yozakura) |
| 18 | Lights for fighters, frame toggle | lights from 0xE24700, frame toggle 0xE24E70 | | every frame | d2s lights |
| 19 | Replay / net record | `Shrine_RecordReplayState` 0x1A21F0: `Shrine_SaveBodyStates` 0x19FD90 when live; `Shrine_PackReplayState` 0x19AAD0 into ReplayData+0x44 during INTRO / FIGHT / KO / OVER 1-3 (and the net buffer) | | every frame | shrine.c (section 6) |

Extra effect 0 is `StubbedOut`. Nothing in the Shrine code range touches DOA props,
wall-break tables or danger-floor damage.

## 5. Areas and transitions

### (a) The chain

| | DOA2U |
|---|---|
| GetNextTransitionID (0x1441B0 / 0x144840), Shrine | 0 -> 1, 1 -> 2, 2 -> 0 |
| SetupSubStage 0x144660 | SubStageID = TransitionID |
| TransitionDefinitions 0x6A7E98, Shrine's row 0x6A7F88 | type 2, offset 0, no reposition (the areas share one space) |
| IsStairTransition 0x101D60 (0x32, 1) | true: TransitionID 1 (area 1) is a **stair transition** |
| Apply a transition | FUN_00102DC0 -> FUN_00145010: PreviousTransitionID, TransitionID 0x87D570, SetupSubStage (SubStageID 0x877C20) |

### (b) Area 0 -> area 1: through the stair head

1. A hit or throw carries a fighter into the 0x21 wall at the stair head. ClassifyWallSplatOnWallHit
   0x103E30 gives WallSplatState 3 (pass-through); no splat.
2. Past it the floor is 15. DetectStageFall 0x107FD0 (the nine skeleton probes of
   CollideWithStages 0xEA080) puts the fighter in InStageFall with the stage-fall move.
3. ProcessStageTransition 0x108200, case 0 / 1: when the faller is down to the ground
   height + the row's offset (0), FUN_00102DC0 switches to TransitionID 1 / area 1
   (StageTransitionPhase 1, StartStageFallLanding, StartStageTransitionJump).
4. **The other fighter does not jump**: StartStageTransitionJump 0x1027B0 returns at once
   on a stair transition (only White Storm upper jumps there).

DOA3 runs the same path (0x21 -> DOA3 0xE; DetectStageFall 0xA77B0; ProcessStageTransition
0xA72A0; ApplyStageTierSwitch 0xA8510), so steps 1-3 port as Koku An's did: an
nk_tier_switch-style override of 0xA8510 that calls `d2s_set_area(1)` and keeps DOA2U's
TransitionID. Step 4 needs the jump suppressed for this stage (0xA6F80 hook: return when
the imported stage is Shrine and the new area is 1).

### (c) Area 1: the tumble

DOA2U's landing handler FUN_00106480 (DOA3 twin 0xAB540) has a stair branch:

| Fighter | DOA2U |
|---|---|
| LYING_DOWN during a stair transition | InStageFall; turned to face down the slope (FUN_000EB590); StartHitReaction(**0x234**) |
| STUNNED_UNHOLDABLE landing, floor (FUN_001025B0) == **7** | TransitionState = the faller: switch to TransitionID 2 / area 2 |
| STUNNED_UNHOLDABLE landing, any other floor | keep tumbling: 0x234 / 0x235 / 0x237 / 0x236 chosen by FUN_0010EB00 |

* FUN_0010BB40 classes the moves: 0x234-0x237 -> 1, 0x238-0x239 -> 3, 0x23A -> 2 (the
  tumble states).
* The stair throws: `HandleStageFallThrowMoves` 0x10EBE0 with the astruct_5 table 0x6A8210
  (7 entries; DOA3's MoveRequirement_ARRAY 0x2D3CD8 has 6). It uses floors 6 / 7: the
  landing move, and FUN_00102DC0 when both fighters are over 6 / 7 during the stair
  transition.
* In ProcessStageTransition case 0 / 1 during a stair transition the switch is
  **immediate**, and fighters more than 1.0 above the new ground get BeginAirborneStageFall.
  This is how the fighter still at the top reaches area 2: the switch drops it. Where it
  lands (x / z unchanged, area 2's grid starts at z -16.25) was not run in DOA2U; check
  it by hand before porting.
* StartWallSplatReactions 0x107550 skips splats during the stair transition.
* InCombo is kept across the switch (FUN_00115CE0).
* Damage (GetDamageToApply 0x10CF00, DANGER_ZONE_FREEFALL): a fall does the throw's
  damage + FUN_00101EC0() = **0x14 (20)** for Shrine. Each tumble move does 1, except the
  first (DamageValueIndex 1). The total is capped at Health - 1: **the stair cannot KO**.

**DOA3 has none of the stair logic.** It has no IsStairTransition, its landing handler
0xAB540 dropped the stair branch, and its ProcessStageTransition 0xA72A0 does not call a
HandleStageFallThrowMoves twin. So the port adds a stage-own stair module in shrine.c:

* a hook at the top of 0xAB540 for the imported Shrine in area 1 that runs DOA2U's
  branch (face down the slope, the tumble move, the floor-7 test from
  `doa2u_stage_floor_type`, the switch to area 2 through 0xA8510's override);
* the switch's BeginAirborneStageFall (DOA3 0xA92C0) for fighters over 1.0;
* no splats in area 1 during the tumble (0xA7990 early return);
* the damage rule (20 on the fall, 1 per tumble hit, never a KO) in DOA3's damage path;
* the stair throws, if DOA3's common motions have them.

**Open: the tumble motions.** 0x234-0x23A are DOA2U common-motion ids. Whether DOA3's
common motion set has the same stair tumbles (and at which ids) is not known. DOA3's
stage-fall moves (0xABC60) are 0x423E-0x4241, 0x4246-0x4249, 0x424C-0x4257, 0x425B,
0x4260-0x4264, 0x4269-0x426C. Check these against DOA2U's 0x234-0x23A by motion data
before anything else; without them the stair port is a slide, not a tumble.

DOA3's CheckStageFallThrowRequirement 0xA96A0 has `if (stage == 0x32) return false` in
kind 0: that is DOA3's own id 0x32, unrelated. In DOA2U, kind 0 needs a 0x16 or a
fall-over wall type, so the over-the-edge stage-fall throws never fire on Shrine; only
the stair throws do.

### (d) Area 2

Fighters land at y ~0.5. The 0x10 wall at the stair foot (z -5.25) closes the stair
behind them. No transition leaves area 2.

### (e) Camera and fade

ProcessStageTransitionCamera 0x33780 gives Shrine wStageTransMode 0 -> FUN_0002FB20,
the generic code-driven shots (no scripted 0x64A560 shots, unlike Koku An). DOA3's
UpdateTierTransitionShotDefault 0x21ED0 (state 6, 0x21DD0) is its twin and the default
for any stage: **nothing to port** beyond letting DOA3's state 6 run. The camera fades
(row 4) set every faded object to 1 during camera state 6.

### (f) Rounds

At round init (FUN_000CE5B0) a round that starts during the stair transition calls
FUN_00102DC0(0) -> the next round starts in area 2. Otherwise the area is kept (a fight
that went down the stair stays at the bottom). DOA3 keeps its tier across rounds
(KOKUAN_PORT.md); ResetTierForRound 0x76DD0 clears 0xC59863 / 0xC59864 / StageMode and
reruns SetupFloorAndWalls, so the port adds one rule at that site: an imported Shrine
round that starts in area 1 goes to area 2 (`d2s_set_area(2)`).

### (g) Danger zones and move bounds

| | DOA2U | Port |
|---|---|---|
| QueryStageBoundaryAndDangerWalls 0x105380 | Shrine case: TransitionID 0 only -> GetBoundaryMoveRequirementMatch -> **1 set at 0x440A70** (`g_dwShrineMoveBoundarySet`): {points 0x440A60, count 2}: (-6.5, -30.7)-(6.5, -30.7), a line across the top plaza under the roof's front edge | `move_bounds_src` case 0x32, area 0: {0x440A70, 1}; areas 1 / 2: none. Sweep-test the side |
| Danger group 0x101B10, fall-over 0x101B80, 0x101C00, 0x101CE0, 0x101E80 (White Storm), 0x1021F0 (Suspension Bridge) | Shrine in none | nothing |
| Fall edges (branch 3), damage floors, fall walls | none | nothing |
| 0x14A380 wall-event hook | Shrine -> `Shrine_HandleWallEvent` 0x19ABA0, called by ProcessWallSplatAndSlamEffects 0x107B60 at 4 sites | shrine.c, fed from DOA3's splat / slam (row 13) |

### (h) Replay of a fall

DOA3 re-runs the fight in its replays, so DetectStageFall / 0xA72A0 / the 0xA8510 override
fire again at the same frames. The stair module must be deterministic (no host RNG in
the tumble choice FUN_0010EB00: check it) and must reset the area to the round's starting
area at the replay's start (the round may have started in area 2).

### Interaction readers that name Shrine

0x33780 (camera mode), 0x101EC0 (fall damage 0x14), 0x105380 (move bounds), 0x143B10
(ground), 0x1441B0 / 0x144840 (next TransitionID), 0x144660 (SubStage), 0x14A380 (wall
event), 0x14A4C0 (surface 2), 0x101D60 (stair transition).

## 6. Replays

DOA2U packs 7 bytes into ReplayData+0x44 each frame (`Shrine_PackReplayState` 0x19AAD0,
from the block at `g_dwShrineReplayBlock` 0xE25E9C, 12 dwords) and unpacks them in a
replay (`Shrine_UnpackReplayState` 0x19AA10):

| Byte | Holds |
|---|---|
| 0 | wall-event slot flags 0xE25E9C / 0xE25EA0 (1 bit each) |
| 1, 2 | wall-event ages 0xE25EA4 / 0xE25EA8 |
| 3 | 8 bits: the four loose objects' states 0xE25EAC-0xE25EB8 + 4 spare (0xE25EBC-0xE25EC8) |
| 4 | the per-fighter "in the stage move" flags 0xE24E98 / 0xE24E99 (packed as (hi) or (lo != 0), unpacked as nibbles: a DOA2U quirk) |
| 5, 6 | the stage-move SE flags 0xE2486C / 0xE2486D |

At a replay's first frame the loose objects are reset (0x1A2290) and put back upright or
knocked over as recorded (0x1A2440). Fireworks, ropes, puffs and the flicker are not
recorded; DOA2U lets them run free in a replay.

Plan for shrine.c (rule 10): keep a host per-frame record of the 7 bytes plus the area,
the loose objects' full state (positions, velocities: DOA3's re-run fight moves them, but
a stage-side physics with float drift will not match) and the firework launch RNG; at
the replay start restore the first frame's state, take the stage SE / wall-event flags
from the record while playing, and restore the live state at the end. Reseed the host
RNG per replay so fireworks repeat.

## 7. Risks, open questions, plan

### Hard parts

1. **Height scale** (area 1 at 1/128): converter + replayer + a gen edit of DOA3's three
   ground readers. Without it the stair cannot be represented at all.
2. **The stair tumble**: DOA3 has no stair branch; the motions 0x234-0x23A may not exist
   in DOA3's common motion set.
3. **D2S_AREAS = 2** (doa2u_stage.h): every per-area array (s_floor2u, s_mb, AreaDef) must
   grow to 3.
4. **Sound**: env_FC.wva 522,184 bytes (> 0x36000), 59 SE records and 178 emitters (d2s.c
   SE_RECS 8 / SE_EMS 12).
5. **Fireworks**: 8 shell kinds and their own point / line draws (about 30 functions).
6. **Water**: the surface sim and the river reflection pass (`d2s_mirror_water`).
7. **Host-side state in replays**: loose objects, ropes, fireworks, the Random calls.
8. **Selection**: the 16-byte variant array 0x9B79C0 (a third singles stage).

### Open questions

* The other ground (y 20.15 over the back of the plaza): its reader (head-hit hook
  0x14A490? the move bounds?).
* Dat sections 3-6: readers not found in the Shrine range.
* Where the fighter still at the top lands when the stair tumble switches to area 2.
* Whether FUN_0010EB00 (the tumble choice) uses Random.

### Build order

1. Files, id, select row (singles), fog, lights, reverb, flyby; D2S_AREAS 3.
2. **Area 0 alone**, as a single-area stage: ground (0x21 -> 0xE, 15 -> 8, CUTs), move
   bounds 0x440A70, the lantern / scenery draw lists, fades, glow, flicker. The fall
   through the stair head ends in a plain DOA3 stage fall at first.
3. **Area 2** as a second single-area test (load it directly with a test switch, as
   DOA3_YOZTEST_STAGE): ground, water pass, water surface.
4. The height-scale gen edit, then **area 1** and the transitions: 0xA8510 override (0
   -> 1, 1 -> 2), no partner jump, the 0xAB540 stair branch, floor 7, damage cap, no
   splats, round-start rule.
5. Effects: puffs / dust, ropes (with the wall-event trigger), loose objects, fireworks.
6. Sound (bank, records, emitters).
7. Replays.

## 8. Notes for the shared core / other agents

* **Per-area height scale.** DOA2U's Ground::Data carries HeightScaleFactor; Shrine's
  stairs use 128. Any other stage with a tall area will too. The converter (`ground_y`,
  `replay_ground`) and DOA3 (MEMF(0x2511BC) in 0xDBE20, 0xDBFF0 / 0xDC005, 0xDC0E0 /
  0xDC12A) both assume 1024.
* **D2S_AREAS** must be 3 for Shrine (Opera, Aerial Gardens and others may need more).
* **0x21 is a pass-through type** in DOA2U, the same as 0x16 (ClassifyWallSplatOnWallHit
  0x103E30, FUN_000F3800): map to DOA3 0xE.
* **IsStairTransition 0x101D60** and the stair branch of FUN_00106480 have no DOA3 twin.
  Any DOA2U stage with a stair transition needs the stage-own module described in
  section 5 (c).
* **StartStageTransitionJump 0x1027B0** returns on a stair transition (only White Storm
  upper jumps).
* **Fall damage** FUN_00101EC0: Shrine adds 0x14; the stair tumble never KOs
  (GetDamageToApply 0x10CF00 caps at Health - 1).
* **Round carryover** FUN_000CE5B0: a round starting in a stair transition moves to its
  end area.
* **Camera** 0x33780: Shrine's mode 0 is DOA3's default state-6 shot; no scripted shots.
* **SE row decoding**: row {a, b, c} -> records 0x7AD138[b]..[b+1], emitters
  0x7AD1C0[c]..[c+1] (u32 arrays). Shrine: 270-328, 496-673.
* **StoryModeDefs** 0x692658: Shrine is a filler only (pool 0x692BA4).
* Shrine is in none of 0x101B10, 0x101B80, 0x101C00, 0x101CE0, 0x101E80, 0x1021F0.

## 9. Ghidra changes (DOA2.xbe)

Functions renamed (Shrine-specific only; plates end with "doa3-recomp: <plan>"):

| Address | Name |
|---|---|
| 0x141A40 | Shrine_InitGroundTop |
| 0x141BC0 | Shrine_InitGroundStairs |
| 0x141CA0 | Shrine_InitGroundBottom |
| 0x19C6B0 | Shrine_Load |
| 0x19C7F0 | Shrine_Unload |
| 0x1A2120 | Shrine_ApplyReplayState |
| 0x1A21F0 | Shrine_RecordReplayState |
| 0x19AA10 | Shrine_UnpackReplayState |
| 0x19AAD0 | Shrine_PackReplayState |
| 0x19FD90 | Shrine_SaveBodyStates |
| 0x19C460 | Shrine_TrackStageMoveSEs |
| 0x19F860 | Shrine_ResetStageState |
| 0x199D80 | Shrine_ApplyLightFlicker |
| 0x19F520 | Shrine_ProcessCameraFades |
| 0x19FB80 | Shrine_ProcessStageSEs |
| 0x19C8F0 | Shrine_ProcessWaterSurface |
| 0x1A1310 | Shrine_DrawLanterns |
| 0x19F040 | Shrine_SpawnStairDust |
| 0x19A180 | Shrine_ProcessDustPuffs |
| 0x19A970 | Shrine_DrawDustPuffs |
| 0x19F3D0 | Shrine_ProcessDebris |
| 0x19EC60 | Shrine_SelectFireworkLaunch |
| 0x199610 | Shrine_LaunchFirework |
| 0x1A1550 | Shrine_ProcessFireworks |
| 0x19E2A0 | Shrine_ProcessFireworkShells |
| 0x19E340 | Shrine_DrawFireworks |
| 0x19B220 | Shrine_ProcessRopes |
| 0x19FEB0 | Shrine_DrawRopes |
| 0x19ABA0 | Shrine_HandleWallEvent |
| 0x1A2510 | Shrine_ProcessLooseBodies |
| 0x1A2440 | Shrine_RestoreBodyStates |
| 0x1A2290 | Shrine_CreateLooseBodies |
| 0x1A28A0 | Shrine_DrawWater |

Globals typed (set_global, each with a plate): `g_abShrineFadeTable` 0x6FA02C (byte[432]),
`g_flShrineBodyStarts` 0x6FD858 (float[28]), `g_dwShrineMoveBoundarySet` 0x440A70
(dword[2]), `g_dwShrineReplayBlock` 0xE25E9C (dword[12]). Already named before this work and
left as they were: `Shrine_Init` 0x1A2B10, `Shrine_UpdateAndDraw` 0x1A2CC0, `Shrine_Lifecycle`
0x19C840, `UpdateFireworkType` 0x197D20, `StageProps_Count2` 0x19AA00. Nothing was written to
Default.xbe. The project was saved (save_all_programs).
