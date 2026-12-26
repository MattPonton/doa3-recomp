# Crimson (DOA2 Ultimate) as a DOA3 stage: research notes and port spec

Follows [STAGE_IMPORT_GUIDE.md](STAGE_IMPORT_GUIDE.md). [KOKUAN_PORT.md](KOKUAN_PORT.md)
is the model for a fall between areas, and [RAYHOUSE_PORT.md](RAYHOUSE_PORT.md) for the
layout of this document. This is a research-complete port spec; nothing is implemented
yet. The Crimson-specific DOA2U functions and tables named here are renamed and commented
in the DOA2.xbe Ghidra project (`Crimson_*`, `CrimsonTop_*`, `CrimsonLower_*`,
`g_flCrimson*`). Each plate comment ends with "doa3-recomp: <plan>". Shared functions
were left alone; findings about them are in section 9.

Crimson is a red Chinese-style building in two stage files:

* **The top (DOA2U id 0x08, KL1)** is a terrace (area 0) with low railings to the north
  and a breakable side to the south. Under the south side is a lower courtyard, held in
  the same file as areas 1 and 2.
* **The lower stage (id 0x21, KL2)** is the street level below the north side, in a
  separate file. It is reached only by falling through the top's north railing.

DOA2U links the two ids as a tier pair. DOA3 inherited the same tier machinery, so most of
the transition can be fed DOA2U's own data (section 5).

**Does DOA3 have this stage?** No. DOA3 has no Crimson and no stage at the same place.
Its debug name table (Default.xbe, 8-byte entries, around 0x29B7EC) keeps DOA2's "THE
CRIMSON (UPPER/LOWER)" strings only as legacy TST names. DOA3's partner table still has
08 -> 0x21 (`g_abStageTierPartner` 0x2FF818, the same layout as DOA2U's
`CompanionStages` 0x695978), but no DOA3 id uses it. The closest DOA3 stages work the
same way but are different places:

* Lost World 0x36 / 0x40 and DOATEC HK 0x35 / 0x3C are two-file tier pairs;
* Azuchi 0x3F / 0x43 switches floors in one file.

So the DOA2U port adds the whole stage: both levels, the falls between them and all of
their effects.

## Status

**Core (rollback.487, STAGE_IMPORT_GUIDE.md 23): built, but multi-tier work is PAUSED (the user, 2026-12-08), and nothing below is tested in a fight.** Built: up to 9 areas, the real area held host-side (`d2s_area`) while the tier byte stays 0 / 1, the per-area height scale (`g_d2s_hscale` in 0xDBE20 / 0xDBFF0 / 0xDC0E0). DOA2U's 0x21 cliff edges can map to DOA3's 0xE stage-fall-throw edge in the AreaDef; the default is off while paused. Multi-area data goes in `D2STiers` through `d2s_tiers_set` (next area, fall damage, landing, scripted fall shots, jump anchors, fall edges, stairs, immediate switch). Ready too: the head-hit hook (`GuestStage.head_hit`, at the end of 0xB7180, DOA3's reaction 0xBADB0) and the tier pair (`lower_id`).

The top and the lower stage are separate DOA3 ids, so each has its own column.

| Step | Top (0x08, KL1, 3 areas) | Lower (0x21, KL2, 2 areas) | Where |
|---|---|---|---|
| 1 Files, T: names, DOA3 ids in 0x4E-0x5D, file rows, **tier pair** | not started; needs the relocated tier-partner table (STAGE_SELECTION_AND_REPLAY.md 6.2) with top -> lower | not started; partner entry 0xFE | d2s.c, doa2u_stage.c |
| 2 Ground, walls, floor (converter) | not started: 3 areas; areas 1 and 2 also have an **other ground** (block 1) | not started: 2 areas | doa2u_stage.c |
| 3 Stage Select, art, flyby, reverb, lights, fog | not started: select row 1, flyby 3 scripts, reverb **per area** | none in Select; no flyby; reverb 62 / 136 | d2s.c |
| 4 Sound: env_KL.wva (one bank for both) + SE records | not started; **614,236 bytes, which needs the bigger stage SE bank** (shared core) | the same bank | d2s.c |
| 5 Stage code (effect inventory, section 4) | not started | not started; it has its own module at 0x25F280-0x263EC0 | new crimson.c |
| 6 Props | none (count 0) | one pole (count 1), and its hit knocks a hanging object | crimson.c, D2SProps |
| 7 Wall breaks | not started: north railing (5 segments), south side (2), area 1/2 pair (switches to area 2), 8 objects, 3 platform objects | not started: hanging objects knocked by wall hits and head hits | crimson.c |
| 8 Danger zones / falls | not started: falls through the north rail lead to the lower stage, falls through the south side to areas 1/2; fall-edge polyline; move bounds (1 set) | no falls out; move bounds (7 sets, match >= 2). The danger-KO flag: 0x261F80 (called from 0x1C4E40, `CrimsonLower_UpdateAndDraw`'s draw pass) sets DOA2U's 0x87D22C = 2 at 0x26201B; the port calls `d2s_danger_ko()` there (STAGE_IMPORT_GUIDE.md 27.3) | crimson.c, 0xAA8C0 |
| 9 Replays | not started; the tier switch in a replay is DOA3's (+0 slot, 0x9A250) | not started | crimson.c |
| 10 Online | off (as the other imported stages) | off | |

## 1. Identity

| | Top | Lower |
|---|---|---|
| DOA2U id | `STAGE_ID_CRIMSON_TOP` **0x08** | `STAGE_ID_CRIMSON_LOWER` **0x21** |
| Callbacks (`StageDrawFuncTables` 0x6E2F78 + id * 0xC) | 0x7015D0: `CrimsonTop_Init` 0x1BAD90, `CrimsonTop_UpdateAndDraw` 0x1BB620, `CrimsonTop_Lifecycle` 0x1B4150 | 0x706EA0: `CrimsonLower_Init` 0x1C4910, `CrimsonLower_UpdateAndDraw` 0x1C6130, `CrimsonLower_Lifecycle` 0x1BDC40 |
| Files (`StageFileIDs` 0x693C30) | 714 / 715 = datahdd.afs **176 / 177**: `stage_KL1.xpr` 6,133,760 bytes, `sKL1_dat.bin` 161,356 bytes | 755 / 756 = datahdd.afs **217 / 218**: `stage_KL2.xpr` 6,209,536 bytes, `sKL2_dat.bin` 200,236 bytes |
| Ambience / SE bank (0x693D90 + id * 2) | 1371 = `env_KL.wva` (datahdd 397), **614,236 bytes** | the same file |
| SE row (0x7AD248 + id * 12) | {1, 2, 2} | {1, 17, 17} |
| Reverb (0x6E3128 + id * 8) | room 34, slow-motion 108 (the stage code overrides the room per area, section 4) | room 62, slow-motion 136 |
| Fog (0x6C9318 + id * 0x20) | mode 3, start 7.7, end 123.34, density 0.0048 | mode 3, start 76.21, end 160.81, density 0.00047 |
| Lights | 0x6C9BF8 + id * 0x140 (fights 0x6CF4B8, win poses 0x6D4D78): copy the rows as the guide says (section 9) | the same tables |
| Flyby (0x63FC90 + id * 8) | 0x63FC28, 3 scripts | none (0) |
| Props (0x6E3360 + id * 4, **not** the guide's 0x6E3480) | 0x7058C8: count ReturnZero, collider ReturnZero, IsDisabled 0x1B28B0, OnImpact ReturnTrue: **no props** | 0x70E738: count 1 (ReturnTrue), collider `CrimsonLower_GetPropCollider` 0x1C21D0, IsDisabled ReturnZero, `CrimsonLower_OnPropImpact` 0x1C2260 -> `CrimsonLower_StartObjectKnock` 0x1C0C70. One pole, position at 0x70E748, radius 0.18, height 10 |
| Code | 0x1B0BD0-0x1BDB2F (0x1BBB90-0x1BD9A0 are not in the top's call tree; the lower stage calls them) | 0x1BDB30, 0x1BDC40-0x1C659F, plus its own module **0x25F280-0x263EC0** (no other stage calls it) |
| Footsteps (`GetStageSurfaceType` 0x14A4C0) | `StageSurfaceSE_CrimsonTop` 0x1B0C40: with TransitionID 0 and floor 8, returns 4 if z < -3.05, else 3; otherwise 0 | `StageSurfaceSE_None` |
| Tier partner (`CompanionStages` 0x695978) | 0x21 | 0xFE (a lower tier) |
| TransitionDefinitions 0x6A7E98 (12-byte rows) | row 0x6A7F58: type 0 (upper), extras `g_flCrimsonTopTransitionExtras` 0x6A7D90, drop offset 0 | row 0x6A7F64: type 1 (lower), extras `g_flCrimsonLowerTransitionExtras` 0x6A7E08, drop offset 0 |

### 1.1 Reachability (a)

| Route | Top 0x08 | Lower 0x21 |
|---|---|---|
| Stage Select (0x6E22A4, rows of 0x18 bytes) | **row 1** (+0xD..+0xF = 08 08 08, name sprite 0x3B, preview 0x12). It is inside span 0 {0, 16} and span 2 {0, 21}, so it is offered in every mode except Tag / Team, whose span 1 {16, 5} is rows 16-20 | no row |
| Random singles (0x692BD0, 21 ids) | yes | no |
| Random Tag / Team (0x692BC8 = {9, 0x37, 0x38, 0x33, 0x36}) | no | no |
| Story (`StoryModeDefs` 0x692658, 7 fights of 12 bytes per story, stage at +6) | fixed fight in story ids **2, 4, 6, 7 and 9**. It is also in the random fill pool 0x692BA4, which fills the 0xFF slots | never fixed and not in the fill pool |
| Survival | no (always Danger Zone) | no |
| By falling | | **only route**: from the top's north railing (TransitionIDs 3, 4, 5) |

The areas inside each file are reached only by play:

* top area 0 is where every fight starts;
* top areas 1 and 2 are reached by falling through the south side (TransitionIDs 1 and 2);
* lower area 0 is reached by TransitionID 3, and lower area 1 by TransitionIDs 4 and 5.

**For DOA3:** the top goes in the singles Stage Select list and the singles random pools.
It stays out of the Tag lists, as in DOA2U. Whether to add it to DOA3's Story pool is the
user's call (guide 10.5 / 10.6). The lower id gets no Select row and no pool entry.

## 2. Files and the dat

Both dats are under the 0x48000 preload limit (STAGE_SELECTION_AND_REPLAY.md 6.3), so
both files fit the two-slot pair. The xprs are 6.1 / 6.2 MB. Check them against DOA3's
per-slot texture budget: Lost World's two xprs must fit together, so compare with those.

**KL1 (`sKL1_dat.bin`, 161,356 bytes):** the section table is read until 0, giving
{0x20, 0x4A0, 0xA4E0, 0x15100, 0x1FCD0}.

| Section | Offset | Size | Contents |
|---|---|---|---|
| 0 | 0x20 | 0x480 | starts {3, 0, 0, 0, 0, 5}: probably the stage's point table (T10 reads dat points of kind 1, the two hanging objects, and kind 2, the 8 breakable objects) |
| 1 | 0x4A0 | 41,024 | **area 0** ground: {grid 0x18, wall vertices 38,384, wall definitions 39,968, end 41,024}, no other ground |
| 2 | 0xA4E0 | 44,064 | **area 1** ground, plus an **other ground** (block 1) at +39,836 / +43,964 / +44,024 |
| 3 | 0x15100 | 43,984 | **area 2** ground (area 1 less the broken pair's 4 walls), with the same other ground |
| 4 | 0x1FCD0 | 31,100 | a `PVX\0` / "0000" block, not identified; copy it (KL2 has one too) |

**KL2 (`sKL2_dat.bin`, 200,236 bytes):** sections {0x20, 0x7060, 0x14430, 0x218A0,
0x23500, 0x2918C, 0x2C1A8}.

| Section | Offset | Size | Contents |
|---|---|---|---|
| 0 | 0x20 | 28,736 | starts {73, ...}: probably the point / object table |
| 1 | 0x7060 | 54,224 | **area 0** ground |
| 2 | 0x14430 | 54,384 | **area 1** ground |
| 3 | 0x218A0 | 7,264 | `aiv\0`: the morph block, which the Lifecycle reads through GetStageData(slot, 3) / 0x602F0 |
| 4 | 0x23500 | 23,692 | `PVX\0` block |
| 5 | 0x2918C | 12,316 | {18, 170, floats}: probably animation / debris tracks (not traced) |
| 6 | 0x2C1A8 | 19,588 | {18, 271, floats}: the same form as section 5 |

### 2.1 Ground per area (b)

`SetupFloorAndWalls` 0x143B10 calls these setup functions by id and SubStageID. All five
are **straight-line constant stores**: the guide's line about `SetupCrimsonLower0`
("may be more than stores") can be dropped. `replay_ground` reads them as they are.

| Area | Setup | Dat section (sub offset) | Cell | ref y | x | z | Grid | Walls | Other ground (block 1) |
|---|---|---|---|---|---|---|---|---|---|
| top 0 | 0x13FBB0 | 1 (+4) | 0.25 | -0.194 | -16.5..17.5 | -20.5..14.25 | 137 x 140 | 132 | none |
| top 1 | 0x13FE10 | 2 (+8) | 0.25 | -0.75 | -17.25..16.5 | -33.25..1.75 | 136 x 141 | 73 | ref y 3.15, x -6.75..5.0, z -20.5..-10.0, 48 x 43, 5 walls (sub offsets +0xC / +0x10 / +0x14) |
| top 2 | 0x13FC90 | 3 (+0xC) | as top 1 | | | | | 69 | the same |
| lower 0 | `Crimson::SetupCrimsonLower0` 0x13FF90 | 1 | 0.25 | 0.32 | -9..33.25 | -25..12 | 170 x 149 | 177 | none |
| lower 1 | 0x140070 | 2 | as lower 0 | | | | | 185 | none |

The other ground pointer is `DAT_00E0D64C` (`Ground::OtherData`, block 1 in
doa2u_stage.c). It is a raised platform over the courtyard at height about 4.15 (the top
of the area-0 structure, seen from below). The platform objects of effect T13 stand on
it.

**LNK pairs for the converter** (`k_stage` AreaDef {va, len, block, in_sec, in_sub, walls
map, floors map}, `out_src`). Each area is its own LNK, written as a -1-area entry in the
way Koku An does it:

| DOA3 stage | Area | Ground (block 0) | Other ground (block 1) | Other LNK sections |
|---|---|---|---|---|
| top | 0 | sec 1 / sub 0 | none | 0, 4 copied |
| top | 1 | sec 2 / sub 0 | sec 2 / sub 3 -> LNK section 6 | 0, 4 copied |
| top | 2 | sec 3 / sub 0 | sec 3 / sub 3 -> LNK section 6 | 0, 4 copied |
| lower | 0 | sec 1 / sub 0 | none | 0, 3-6 copied |
| lower | 1 | sec 2 / sub 0 | none | 0, 3-6 copied |

### 2.2 Floor values and walls

A dump of each ground (cells; heights include the `+ 1.0`):

| Ground | Floor values | Walls by type |
|---|---|---|
| top 0 | 0: 1196 (x -16.5..17.5, z -10..4, h 1.05-1.2); 4: 1004 (z -10..-0.75); **8: 860** (z -6.75..4.25, the wooden floor that the footstep function tells apart); 15: outside | 0x10 x14, 0x12 x9, **0x14 x26** (0.78-2.84 tall), 0x17 x7 (~2.0), 0x1A x37, 0x1F x16 (1.78-2.82), 0xFE x23 |
| top 1 | 0: 1099 (z -21.25..-11.5, h 0.25-0.33); **6: 43** (x -10..2.25, z -13.5..-11.5); 15 | 0x10 x11, 0x12 x11, 0x1A x14, 0x1F x19, 0xFE x18 |
| top 1 other | 10: 1339, 13: 331, 15: 394 (h 4.15) | 0x0D x5 |
| top 2 | as top 1 (0: 1107) | 0x10 x10, 0x12 x13, 0x1A x14, 0x1F x14, 0xFE x18 |
| lower 0 | 0: 4354 (z -16.75..2.5, h 1.36-1.5); 15 | 0x12 x69, 0x14 x18 (1.56-2.06), 0x1A x43, 0x1F x18, 0xFE x29 |
| lower 1 | 0: 4634 (z to 3.75); 15 | 0x12 x84, 0x17 x11 (1.75-1.93), 0x1A x39, 0x1F x22, 0xFE x29 |

Mapping (guide 8.3 / 8.4):

* Floor **8 must map below DOA3's 8**: a value of 8 or more splats fighters in the open.
  Use DOA3 0 or 4, and keep DOA2U's 0 / 4 / 8 in `s_floor2u` for the footsteps.
* Floor 6 in area 1 is slippery in DOA2U (0x104AE0) and lies under the water surface
  (the water module draws the top at y - 0.105). Map it to DOA3 6 (water, slips).
* Floor 15 maps to DOA3 >= 8, as usual. This is the danger floor that DetectStageFall
  reads.
* The other ground's 10 / 13 are raised ground. How DOA3 should receive them is still
  open (guide 21).
* **0x14 walls on the top** are the north railing and the south side (heights 0.78-2.84).
  Cut them at 1.2: the low parts become DOA3's fall-over wall (0x18, as Koku An's
  walkway) and the tall parts become 10.
* **0x14 walls on the lower stage** are all over 1.2, so they become full walls (10).
  Lower is in DOA2U's 0x101B10 group, which keeps WallSplatState 4 with no fall. DOA3 has
  no such rule, and only the lower's wall-hit SE events read it, so nothing is lost.
* 0x1F walls are always tall here (1.78-2.82). They are splat walls (10), and
  0x14A380 fires the stage events on them.
* 0x12 / 0x17 / 0x1A map to splat walls (10, or 0x14 where under 1.2), 0x10 to 8, and
  the other ground's 0x0D to its DOA3 low-wall equivalent. Run the per-type height dump
  before you choose.

## 3. Stage Select, art, sound

* Row 1 of DOA2U's table: name sprite 0x3B, preview 0x12, set 5 (spStgsel.xpr). In DOA3
  the top takes a singles row only. The lower id has no row, but it needs its T: name
  for the debug lists.
* Flyby: 0x63FC28, 3 scripts, top only.
* **Reverb:** the top's UpdateAndDraw calls `ApplyStageReverbRoom(0x706D68[SubStageID])`
  every frame: {34, 35, 35} for areas 0 / 1 / 2. During camera states 6 / 0x1B it uses
  area 0's room. The slow-motion room comes from `GetStageSlowMotionReverbRoom` 0x14A140:
  stage 8 gives `0x6D - (Sub != 1)`, which is 109 in area 1 and 108 in areas 0 **and 2**.
  That looks like a DOA2U slip (area 2 is area 1 with a pair broken). Copy it as it is.
* **Sound:** env_KL.wva (614,236 bytes) serves both ids. It is far over DOA3's 0x36000
  stage SE slot, so it waits on the shared change (RAYHOUSE_PORT.md: repoint 0x2D3E90 /
  0x2D3E94). SE records used by the stage code: 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1F, 0x22,
  0x23, 0x25, 32, 33, 34, 36 (top); 0xDF, 0x14A, 0xE0 and the ids at 0x70E920 / 0x70E928
  (lower). Count the emitters against SE_EMS once the records are dumped.

## 4. Effect inventory

Everything the UpdateAndDraw and Lifecycle of each id call, as reached from their call
trees. "Fight" means it runs in fights and replays; "cutscene" means only in the stage's
cutscenes. Status is "not started" for every row.

### 4.1 Top (0x08)

| # | Effect | DOA2U | Fight / cutscene | Proposed DOA3 / host mechanism |
|---|---|---|---|---|
| T1 | Stage matrix (0, 1, 0), light save / restore, draw lists | `CrimsonTop_UpdateAndDraw` 0x1BB620 | both | d2s draw lists, as Koku An |
| T2 | Render flags and the lens-flare occlusion pass | 0x1B10D0 -> 0x2775B0(0x706E10) | both | shared host lens flare (MIYAMA_PORT.md) |
| T3 | StageFx fades (skipped in camera states 6 / 0x1B) | Init: 0x2647B0(4, 0x701A28, 0x21, 0x702160, 0x16); per frame 0x2677D0 | both | shared StageFx port (DOWNTOWN_PORT.md) |
| T4 | Water surface (top only; floor 6 of area 1 lies under it) | 0x27D840, 0x27DEF0, 0x27CB40, 0x27CC10 (draws at y - 0.105); 0x27FBF0 sets the height callback 0xE650A4 = 0x27DBA0; 0x14C0B0 group | fight | shared water module (ISLAND_PORT.md) |
| T5 | Reverb by area | 0x706D68 {34, 35, 35} | fight | d2s reverb per area (section 3) |
| T6 | Extra effects 1 / 3 / 5 | 0x1B8C60, 0x1B8D40, `CrimsonTop_DrawLensFlareExtra` 0x1B8DA0 (0x276EE0, 0x702260 / 0x706E10) | both | d2s extra-effect slots; 5 is the shared lens flare |
| T7 | Fighter lights by area | `CrimsonTop_ApplyAreaFighterLights` 0x1BA180: blends toward the set at 0x7069B0 in areas 1 / 2, step 0.05 a frame | fight | host blend over DOA3's fighter lights (0xBC680) |
| T8 | **North railing break** | `CrimsonTop_ProcessNorthRailBreaks` 0x1BA3D0 -> `CrimsonTop_StartRailBreak` 0x1B8E00. A fighter in WallSplatState 4 at z >= -5 breaks the segment under it: x < -4.04 / -1.8 / -0.1 / 2.95 / else gives segment 0-4 (centres `g_flCrimsonTopRailSegments` 0x702408). 15 debris pieces, SE 0x18, rumble 0x2B6; segment 4 also spawns 0x1B12E0 pieces. Reset on intro / round reset | fight | crimson.c, triggered by DOA3's over-the-wall fall on the converted rail walls (0x18) |
| T9 | **South side break** | `CrimsonTop_ProcessSouthBreak` 0x1B91C0 -> `CrimsonTop_StartSouthBreak` 0x1B9030. WallSplatState 4 at z < -5: side 0 if x < 1.116 (debris 0x702478), else side 1 (0x7038B8). 220 frames, SE 0x19, rumble 0x2B6; sets 0xE2E2DC | fight | crimson.c; leads to TransitionID 1 / 2 (section 5) |
| T10 | **Area 1 / 2 wall-hit events** | `CrimsonTop_HandleWallSplatEvent` 0x1BA360 (from 0x14A380). Area 0: SE 0x1A at the fighter. Areas 1 / 2: 0x1B75E0 swings 2 hanging objects (0xE2D9AC, dat points of kind 1); 0x1B7E60 plays SE 36 once near (0.772, 1.611, -19.327); 0x1B5500 breaks the pair at (3.869, -0.508, -13.777) within 0.8 (`CrimsonTop_BreakObjectPair` 0x1B2580: 50 pieces, SE 0x17 / 0x16, then **0x144850(2): area 2's ground**); otherwise `CrimsonTop_BreakNearestObject` 0x1B99F0 breaks the nearest of 8 objects (0x706D84, dat points of kind 2) through 0x1B9980, SE 0x25 | fight | crimson.c from the imported stage's wall-hit hook (StartWallSplatReactions 0xA7990); the pair break calls d2s_set_area(2) |
| T11 | **Platform slam breaks** | `CrimsonTop_ProcessPlatformSlamBreaks` 0x1BA800, 0x1B5690, 0x1B9890: 3 objects at (0.662, 3.166, -14.356), (-1.712, 3.174, -17.853), (3.184, 3.174, -17.853), triggered by DAT_00DF3A78[f] (written by ProcessWallSplatAndSlamEffects 0x107B60); SE 34 / 33 / 32; 0x1B2CC0 plays SE 0x23 | fight | crimson.c from DOA3's slam (GroundSlamType, 0xA8B10) near each object |
| T12 | Ambient sound | `CrimsonTop_ProcessAmbientSounds` 0x1B9510: SE records 0x1F / 0x22 | both | d2s ambient loop |
| T13 | Debris and particles | 0x1B59A0, 0x1B5D90, 0x1B6110, 0x1B66E0, 0x1B6BB0, 0x1B6E60, 0x1B72F0, 0x1B76B0, 0x1B7F10, 0x1B8390, 0x1B8830 (update / draw pairs for T8-T11; not yet sorted one by one) | fight | host debris pools in crimson.c |
| T14 | UV / texture animation | 0x1B28D0 (texture swap through 0x286330 on objects 0x1E4 / 4..., with a camera-dot term), 0x1B2D10 | both | d2s texture-swap helper |
| T15 | Cutscene 0xE hooks | 0x1B4240 | cutscene | only if the cutscene is ported |
| T16 | Net sync | in UpdateAndDraw | online | not ported |
| T17 | SE stop in replay / training | Init 0x1BAD90 | | d2s_live_fight gating |
| T18 | Footsteps | `StageSurfaceSE_CrimsonTop` 0x1B0C40 (floor 8 gives 3 or 4 by z), via 0x14B400 | fight | d2s footsteps from `s_floor2u` |

### 4.2 Lower (0x21)

| # | Effect | DOA2U | Fight / cutscene | Proposed DOA3 / host mechanism |
|---|---|---|---|---|
| L1 | Lifecycle: morph block and post-effect shaders | `CrimsonLower_Lifecycle` 0x1BDC40. Message 1: GetStageData(slot, 3) (`aiv`, dat section 3) -> 0x602F0 (PrepareMorphBlockRuntime); post-effect shaders 0x260A90. Message 2: release, 0x260B80 | both | host morph-block port; shaders through the d3d post path |
| L2 | **Arrival collapse** | `CrimsonLower_ProcessArrivalCollapse` 0x263300: runs when 0x101E90 (transition phase) is set and TransitionID is 3. 170 frames (record +0x4C); 3 animation tracks (0x790F18, evaluator 0x265BC0); 5 parts falling on frames from 0x444B14; 3 crashes on frames from 0x444B28 with SetShake and rumble 0x88A; debris pools; SE 0xDF | fight | crimson.c, started from the tier switch with TransitionID 3 |
| L3 | Animated parts (3 tracks at 0x706EF8) | 0x1C5030: 0x265BC0 live, 0x265BF0 with the replay frame (+0x48 & 0x1FF); stops SE 0x14A and 0x26A6E0(1, 0xE0); state 0x70E960 / 0x70E958 | fight | crimson.c |
| L4 | Bouncing debris (9 pieces) | 0x1C3B70: state 0xE2F4E8 (0 -> 1 -> 2), gravity 0.004, bounce -0.4, 0x1BF830 floor test | fight | crimson.c |
| L5 | Wall-splat SE events | 0x263AF0 | fight | crimson.c |
| L6 | **Hanging objects** (6 of 0x140 bytes at *0x70E6D4) | head hit: `CrimsonLower_HandleHeadHit` 0x1C1050 (from 0x14A490 in UpdateHitStates 0x116030): an object at rest within 0.4 of the head hurt sphere (0x264F30) swings (`CrimsonLower_StartHangingObjectSwing` 0x1C0D30: 4 parts, random spin, 91 frames); wall hit or pole impact: `CrimsonLower_StartObjectKnock` 0x1C0C70 (0x46 frames, SE through 0x266850 / 0x70E924) | fight | the shared d2s_head_hit hook (ISLAND_PORT.md), plus crimson.c |
| L7 | **Wall-hit events** | `CrimsonLower_HandleWallSplatEvent` 0x1C48E0 (from 0x14A380): 0x1C2DC0 (objects within 2.0 of the rows at 0x709128) -> 0x1C2CE0; 0x1C04A0 (within 1.0 of the pair at 0x70E684) -> 0x1C03A0; 0x1C0FC0 (within 1.4 of 2 points at 0x70E6B4) -> 0x1C0C70; 0x1BC980 (the nearest of 2 at 0x706E80, within 0.25) -> 0x1BC900 | fight | crimson.c from the wall-hit hook |
| L8 | The pole prop | collider 0x1C21D0 (radius 0.18, height 10), impact 0x1C2260 -> 0x1C0C70 | fight | D2SProps, as Koku An's lantern posts (no reaction of its own) |
| L9 | StageFx | 0x2647B0(4, 0x7075E8, 0x20, 0x443B60, 0x14) | both | shared StageFx |
| L10 | Lens flare | 0x2775B0(0x70F140); extra 5 = 0x1BDE00 | both | shared lens flare |
| L11 | Extra effects 1 / 3 | 0x1C4D90, 0x1C4E40 | both | d2s extra slots |
| L12 | Texture-cycle object 0x240 | 0x70E758 | both | d2s texture-swap helper |
| L13 | Fade objects 0x73 at 4 places | in UpdateAndDraw | both | host |
| L14 | Its own camera work | 0x1BDD90, 0x1BE3A0, 0x1BEDB0, 0x1C0950, 0x1C19E0, 0x1C1FA0, 0x1C2280, 0x1C3350 (camera reads; the arrival shots) | fight | fold into the fall camera (section 5.4) |
| L15 | Random particles | 0x1BEAF0, 0x1BF020, 0x1BF130, 0x1BF990, 0x1BFD20, 0x1C03A0, 0x1C10E0, 0x1C1700, 0x1C1C40 (not yet sorted one by one) | fight | host particles |
| L16 | Lights / net | lights in UpdateAndDraw; net sync | | lights per section 9 of the guide; net not ported |

## 5. Transitions (c) and their DOA3 mapping (d)

### 5.1 DOA2U: which hit leads where

**The decision.** As on Koku An, a stage fall starts only when DetectStageFall 0x107FD0
sees all nine skeleton probes over the danger floor (floor 15) with a wall near (Fighter
+0x55 = 0xF). On the top, IsStageFallOverWallAllowed 0x101B80 includes stage 8 in every
SubStageID, so a hit into a low 0x14 wall gives WallSplatState 4 and the fighter goes
over it. The railing and side break effects (T8 / T9) react to that state.

Only area 0 has 0x14 walls. Areas 1 / 2 and the lower stage have no fall walls, so they
have no falls out.

**The TransitionID.** 0x145010 sets `PreviousTransitionID` and asks
`GetNextTransitionID` 0x1441B0 (a copy at 0x144840). Stage 8 goes to
`StageTransition_SelectByFighterPos` 0x1B4030. It uses the wall-splatted fighter's
position (id 0 / 1), or for a throw the midpoint (0x87D3A4 / 0x877EF4). From TransitionID
0:

| Where | TransitionID | Result |
|---|---|---|
| z < -5 (south) | 1, or 2 once 0xE2E2DC is set | the same file: SubStageID (0x7058E8 != 0) + 1, i.e. area 1, or area 2 after the pair break |
| z >= -5, x <= 0 | 3 | **loads the lower stage**, lower area 0, with the collapse (L2) |
| z >= -5, 0 < x <= 3 | 5 | loads the lower stage, lower area 1 |
| z >= -5, x > 3 | 5 if a stage-fall throw is in progress (0x1020D0, table 0x6A8210, 7 rows), else 4 | loads the lower stage, lower area 1 |

The function also writes 0xE2D7DC, which 0x1B0BD0 reads. Stage 0x21 falls into the
default case: 0, so there are no transitions out of the lower stage. `SetupSubStage`
0x144660 gives the area:

* top: SubStageID = (0x7058E8 != 0) + 1 when TransitionID != 0;
* lower: SubStageID = (TransitionID != 3).

**The transition rows** (`TransitionDefinitions` 0x6A7E98). Each extra is 0x14 bytes:
{Vec3 pos, u16 rot, u8 LoadsOtherStage, u8 TransitionType, u8 dynamic, pad}.

| Extras | Index | pos | rot | loads | type |
|---|---|---|---|---|---|
| top 0x6A7D90 | 0-2 | 0 | 0 | 0 | 0 |
| top | 3-5 | (14.742, -25.702, 7.749) | 0x8000 | 1 | 0 |
| lower 0x6A7E08 | 0 | (14.742, -25.702, 7.749) | 0x8000 | 1 | 1 (back up) |
| lower | 1-2 | 0 | 0 | 0 | 0 |
| lower | 3-5 | (14.742, -25.702, 7.749) | 0x8000 | 1 | 0 |

The lower stage's coordinates are the top's coordinates less pos, turned by 0x8000 (half
a turn).

**During the fall** (ProcessStageTransition / UpdateWallAndFallingInteractions
0x108200). These are Crimson branches in shared code:

* lower case, state 3: TransitionID 3 waits while the faller's y > 15.218; TransitionID 4
  (with no stage-fall throw) waits while y > 9.1;
* state 5: TransitionID 4 goes to state 6 when y <= ground + 1.3;
* StartStageFallLanding also fires at state 4 for TransitionID 3;
* `PredictStageFallLanding` 0xF63F0: lower TransitionID 3 lands at (19.618, -3.03); there
  is a special case for TransitionID 4;
* `StepStageTransitionTrajectory` 0xF6A20 and 0xF55A0 have lower TransitionID 4
  branches;
* 0xF55A0 asks 0x14AF60, and on the lower stage `CrimsonLower_GetTrajectoryLandingPoints`
  0x1C2470 answers: for TransitionID 5 only, the points 0x70F1A0 (6.964, 2.3, -2.136)
  and 0x70F194; it returns 2 during a stage-fall throw, otherwise 3;
* 0x106480: lower, state > 3, with 0x100C00 / 0x1018E0;
* 0x106AA0: top area 1 skips the prop check.

**The other fighter's jump.** `GetStageTransitionAnchor` 0x14B010 gives the jumper's
start:

* top: `Crimson_SelectTopTransitionAnchor` 0x1B0BE0, which gives TransitionID 1 ->
  (-0.771, y, -9.24) and 2 -> (3.226, y, -10.763);
* lower: none (ReturnZero).

`StartStageTransitionJump` 0x1027B0 skips on lower TransitionID 3 while the state is
below 4. 0x1022D0 returns the jump move 0x34 on the lower stage. IsStairTransition has no
Crimson case.

**Damage.** 0x101EC0, called by GetDamageToApply 0x10CFB6 and ApplyDamageToFighters
0x115B31:

* top (a fall to area 1 / 2): **20**;
* lower: TransitionID 3 -> **60**, 4 -> **40**, otherwise (5) **50**.

**Camera.** ProcessStageTransitionCamera 0x33780 has no Crimson case: wStageTransMode
0xFFFF, so it falls back to the preferred camera state. The scripted shots (state 0x1B,
table 0x64A560, 20-byte rows {script, keyframes, stage, TransitionID, fifth key}; the
first group of matching rows wins) are:

| Stage | TransitionID | Fifth key | Shots |
|---|---|---|---|
| 8 | 1 | -1 | 0x647CA8 |
| 8 | 2 | -1 | 0x647D68 |
| 0x21 | 3 / 4 / 5 | 4 and 0x11 (two groups) | 0x64A440 / 0x64A4A0 / 0x64A500 |
| 0x21 | 5 | -1 | 0x647E28, 0x647E88 |

The catch-all row 0x647388 covers anything else. The camera functions 0x2F120 / 0x2F2E0
have lower-stage cases using 0x1020D0 and TransitionID 5. 0x101E90 returns
TransitionState / 2 - 1 when the phase is set and the state is 4 or 6; the lower stage's
code uses it to start L2.

**Round-state carryover.** Not traced to the end in this pass. TransitionID is written
at the change (0x145010) and by the stage load 0x12E720 (to SubStageID, 0 for Crimson).
Verify by play whether DOA2U starts the next round on the lower stage. On the DOA3 side,
ResetTierForRound decides, as on Koku An. The top's breaks reset on intro / round reset.
The lower's collapse runs only after a TransitionID 3 arrival.

**Replay of a fall.** The camera reads the faller mask from replay record +4 & 3. The
stage effects replay from ReplayData +0x44 bits (section 7).

### 5.2 DOA3 has the same machinery: feed it Crimson's data

DOA3's tier code is DOA2U's, renamed. Feed it DOA2U's data rather than reimplementing it:

| DOA2U | DOA3 | What to feed / hook |
|---|---|---|
| `CompanionStages` 0x695978 | `g_abStageTierPartner` 0x2FF818 | relocated table (STAGE_SELECTION_AND_REPLAY.md 6.2): top id -> lower id, lower id -> 0xFE |
| TransitionDefinitions 0x6A7E98 + extras | **0x21FC58** (same 12-byte rows, the same 0x14 extras; read by 0xA8370 and FindStageTransitionDefinition 0xA8420, both with the literal 0x21FC58, 0xFF the end) | relocate it, append rows {top id, 0, extras = copy of 0x6A7D90, 0.0} and {lower id, 1, extras = copy of 0x6A7E08, 0.0}. ApplyStageTierSwitch 0xA8510's type-0 path then does the pos / rot (0x8000) move and the bank swap through WaitForTierPartnerLoad 0x7D4F0, exactly as DOA2U 0x102DC0 |
| 0x145010 / GetNextTransitionID 0x1441B0 | **0xDBCC0** (called first in 0xA8510; its switch has DOA3 ids only, so the default sets 0) | hook the imported top: TransitionID from DOA2U's 0x1B4030 rule (the same inputs: fighter id or 0x5A26C4 / 0x5964F4) |
| SetupSubStage 0x144660 | **0xA8460** (StageMode = the area) | hook: top area = (pair broken) + 1; lower area = (TransitionID != 3); call d2s_set_area |
| 0x101EC0 fall damage | **GetFallDamageForPlayer 0xA68C0** (default 20: right for the top) | hook the lower id: 60 / 40 / 50 by TransitionID |
| DetectStageFall 0x107FD0 | DetectStageFall 0xA77B0 | nothing: DOA3 decides, as on Koku An |
| IsStageFallOverWallAllowed 0x101B80 (8 in all areas) | CheckStageFallOverAllowed 0xABAE0 / CheckStageWallThrowFallAllowed 0xABB40 | approve the imported top id in area 0, as Koku An's 0x57 |
| StartWallSplatReactions 0x107550 | 0xA7990 | run the branch Koku An uses (Lorelei's, with Crimson's moves) for the rail walls. The close splat (0x2D3CA8) stays (guide 8.5) |
| IsLowWallSplat 0x1062E0 (by height) | `IsFullWallSplatType` 0xAB240 (by type) | the converter's 1.2 cut gives 0x18 / 10. A new id > 0x4D hits 0xAB240's default; check that it treats 0x18 as low |
| PredictStageFallLanding 0xF63F0, 0x14AF60 landing points | PredictStageFallLanding 0xA1F00, StepStageTransitionTrajectory 0xA2800 | hook for lower TransitionID 3 (19.618, -3.03) and 5 (0x70F1A0 / 0x70F194) |
| GetStageTransitionAnchor 0x14B010 | StartStageTransitionJump 0xA6F80 / AimStageTransitionJump 0xA2AF0 | top anchors for TransitionIDs 1 / 2 (Koku An's method); none for the lower |
| state 0x1B shots (0x64A560) | ProcessTierTransitionCameraState 0x21DD0 / SelectCameraStateForTierChange 0x244C0 | the Koku An method: read DOA2U's Crimson rows, end condition 5 |
| round start | ResetTierForRound 0x76DD0 / 0x1898D0 | DOA3's own, as Koku An ("later rounds stay there") |

**Lost World is not quite the template.** Its extras have pos 0 and the "dynamic" byte
set, so 0xA8370 asks 0x1197F0 for the offset. Crimson's extras carry a fixed offset and
rotation, and 0xA8510's type-0 path already handles that. DOATEC HK (0x35, extras
0x21FB68) is the fixed-offset case to test against.

**Same-file transitions (TransitionIDs 1 / 2).** Their extras have loads 0 and type 0
with pos 0. 0xA8370 returns 0, so 0xA8510 moves the fighters by zero and changes nothing
else. The area change therefore needs the 0xA8460 hook (d2s_set_area), which is Koku An's
`nk_tier_switch` generalised. The floor and walls are re-run as SetupFloorAndWalls does
it, so d2s_after_floor applies.

## 6. Danger zones and boundaries

All of these are in QueryStageBoundaryAndDangerWalls 0x105380; the DOA3 counterpart is
0xAA8C0.

* **Fall edges** (FALLING, phase 0), top area 0 only: one set at 0x440DF0 -> 0x440DC8,
  5 points (8.5, 5.32) (6.97, 7.09) (-5.22, 6.76) (-6.18, 5.54) (-7.5, 4.57). It returns
  type 0x19 and reflects the air velocity at half speed. This is the line just past the
  north rail. Port it per stage (`fall_edges`, guide 8.6).
* **Move-dependent bounds** (type 0x11, guide 8.6, DOA3's type 9 rule):
  * top area 0: one set at 0x4405E4 -> 0x4405CC: (6.46, -11.41) (6.42, -4.71) (8.5, -4.65);
  * lower: match >= 2 only, 7 sets at 0x440700 (points at 0x4405F0, 0x440638, 0x440678,
    0x440698, 0x4406B0, 0x4406C8, 0x4406E8). DOA3 takes the group for levels 2 / 3.
* No damage floor. The stage falls are the danger. The lower id is in the 0x101B10 group
  (WallSplatState 4 kept with no fall); that matters only to L5. Since 2026-12-20 the
  converter writes its full 0x14 walls as DOA3's danger wall 0xC (STAGE_IMPORT_GUIDE
  27.2), so a triggered splat on them is state 4 with DOA2U's danger damage, as DOA2U's
  0x107550 gives it.
* CheckSecondaryFallOverStage 0x101C00 and 0x101C70 have no Crimson case.
* HandleStageFallThrowMoves 0x10EBE0 / CheckStageFallThrow 0x10BEC0: the stage-fall
  throws need a 0x21 wall in reach. Crimson has none, so those throws do not start here.
  The throw table 0x6A8210 matters only through 0x1020D0 (TransitionID 5 against 4; the
  lower camera). Floor 6 in top area 1 is a landing edge for those moves, but no throw
  reaches it.

## 7. Replays

DOA2U records the stage state each frame:

| Field | Top | Lower |
|---|---|---|
| +0x44 bits | 0-1 south break, 2-5 north rail segments, 6-7 the pair, 12-15 and 20 platform objects, 21 and up the 8 objects | 0 collapse, 5 / 7-8 the animated parts (L3), 6 the debris state (L4) |
| +0x48 | | animation frame & 0x1FF |
| +0x4C | | collapse frame |

In DOA3:

* the tier pair replays through DOA3's own record (+0 slot, ReplayApplyStageState
  0x9A250, which re-runs SetupFloorAndWalls). The area must be part of the host snapshot
  so that d2s_after_floor rebuilds the right ground;
* the break bitmasks, collapse frame and animation frame go into the host snapshot ring
  (STAGE_SELECTION_AND_REPLAY.md 5.4);
* the fall camera in a replay takes its faller from DOA3's record.

## 8. Suggested build order (e)

1. **Ids and files:** two DOA3 ids, file rows, the relocated tier-partner table (top ->
   lower), and the relocated 0x21FC58 with both rows. Check that both load and that the
   bank swap works from a debug switch.
2. **Converter:** 5 LNKs (the top's 3, two with the other ground; the lower's 2). Map
   floor 8 below 8 and 6 to water. Cut the 0x14 walls at 1.2. Dump and log the counts.
3. **Presentation:** Select row (singles), art, flyby, reverb per area, lights, fog.
4. **Sound:** env_KL on the bigger SE bank (shared). Do this after that change.
5. **The north fall** (TransitionIDs 3 / 4 / 5):
   * the fall-over approval and the 0xA7990 branch;
   * the 0xDBCC0 / 0xA8460 hooks;
   * damage (0xA68C0);
   * landing points (0xA1F00);
   * the fall camera;
   * the rail break (T8) on the same trigger.
6. **The south fall** (TransitionIDs 1 / 2), same file:
   * d2s_set_area;
   * the jump anchors;
   * the south break (T9).
7. **Areas 1 / 2:** wall events (T10) with the pair break -> area 2, the platform slams
   (T11), water (T4), the fighter-light blend (T7).
8. **Lower stage:** the collapse (L2-L4), the hanging objects with the head-hit hook (L6,
   shared with Island), wall events (L7), the pole (L8), the morph block (L1).
9. **Common effects:** StageFx, lens flare, texture swaps, ambient sound, debris.
10. **Replays**, then a test pass in every mode that reaches the top (singles, Story,
    random).

Hard parts:

* two-file tier pair on imported ids (first of its kind);
* the morph block and post-effect shaders of the lower stage (L1);
* the SE bank size;
* the other ground in areas 1 / 2;
* the many debris systems.

## 9. Notes for the shared core and other agents

* **Prop interface table:** DOA2U's base is **0x6E3360 + id * 4**, not 0x6E3480 as the
  guide's table says. Its readers are GetPropCount 0x14A1AE, GetPropInfo, IsPropInactive
  and CallPropOnImpact. Checks: Koku An -> 0x750E38, Yozakura -> 0x74EF7C, Island ->
  0x6ED610.
* **All five Crimson ground setups are plain stores** (0x13FBB0, 0x13FE10, 0x13FC90,
  0x13FF90, 0x140070). Guide line 493 can drop its caution about `SetupCrimsonLower0`.
* **DOA3 0x21FC58** is the twin of DOA2U's TransitionDefinitions (same rows, same 0x14
  extras). It has no rows for imported ids, so it is a relocation candidate for every
  multi-tier import (Crimson, White Storm, Aerial Gardens, Demon's Church, Dragon Hill).
  The extras' +0x10 byte is a "dynamic offset" flag (0xA8370 -> 0x1197F0).
* **DOA3 0xDBCC0** = DOA2U 0x145010 (PreviousTransitionID, GetNextTransitionID, then
  0xA8460 = SetupSubStage). It writes 0xC59864 / 0xC59863. Imported multi-area stages
  should hook here and at 0xA8460 instead of overriding the whole of 0xA8510.
* **DOA3 GetFallDamageForPlayer 0xA68C0** = DOA2U 0x101EC0 (default 20).
* **The fall camera table 0x64A560** has 20-byte rows; its fifth key is 4, 0x11 or -1.
  The table runs to 0x64B280 (168 rows).
* **0x14AF60** (unnamed): the stage's trajectory landing points, called from 0xF55A0.
  Cases: White Storm lower, Aerial Gardens lower, Dragon Hill upper, Crimson lower,
  Safari, Suspension Bridge.
* **0x101B10 group** includes 0x21 (BIOLAB_PORT.md).
* **GetStageSlowMotionReverbRoom 0x14A140** gives 108 for Crimson area 2. That is
  probably a DOA2U slip; keep it.
* The head-hit hook 0x14A490 serves Island and Crimson lower. One d2s_head_hit should
  serve both (ISLAND_PORT.md). DOA3's move for common move 0x20C is still unknown.
* Crimson's SE bank (614,236 bytes) is one more reason for the bigger stage SE buffer.

## 10. Ghidra changes (DOA2.xbe)

Each function below was `FUN_...`; each now has a plate ending "doa3-recomp: <plan>".
The programs were saved.

| Address | Name |
|---|---|
| 0x1B0BE0 | `Crimson_SelectTopTransitionAnchor` |
| 0x1BA3D0 | `CrimsonTop_ProcessNorthRailBreaks` |
| 0x1B8E00 | `CrimsonTop_StartRailBreak` |
| 0x1B91C0 | `CrimsonTop_ProcessSouthBreak` |
| 0x1B9030 | `CrimsonTop_StartSouthBreak` |
| 0x1BA360 | `CrimsonTop_HandleWallSplatEvent` |
| 0x1B2580 | `CrimsonTop_BreakObjectPair` |
| 0x1B99F0 | `CrimsonTop_BreakNearestObject` |
| 0x1BA180 | `CrimsonTop_ApplyAreaFighterLights` |
| 0x1B8DA0 | `CrimsonTop_DrawLensFlareExtra` |
| 0x1BA800 | `CrimsonTop_ProcessPlatformSlamBreaks` |
| 0x1B9510 | `CrimsonTop_ProcessAmbientSounds` |
| 0x263300 | `CrimsonLower_ProcessArrivalCollapse` |
| 0x1C1050 | `CrimsonLower_HandleHeadHit` |
| 0x1C0D30 | `CrimsonLower_StartHangingObjectSwing` |
| 0x1C48E0 | `CrimsonLower_HandleWallSplatEvent` |
| 0x1C0C70 | `CrimsonLower_StartObjectKnock` |
| 0x1C2470 | `CrimsonLower_GetTrajectoryLandingPoints` |

Typed globals (set_global, with plates):

* `g_flCrimsonTopRailSegments` 0x702408, float[20]: 5 vec4 centres;
* `g_flCrimsonTopTransitionExtras` 0x6A7D90, float[30];
* `g_flCrimsonLowerTransitionExtras` 0x6A7E08, float[30].

These names were already set and were left alone: `StageTransition_SelectByFighterPos`
0x1B4030, `StageSurfaceSE_CrimsonTop` 0x1B0C40, the Init / UpdateAndDraw / Lifecycle
names, `CrimsonLower_GetPropCollider` / `CrimsonLower_OnPropImpact` and
`Crimson::SetupCrimsonLower0`.

No shared function was renamed or re-commented. That covers 0x105380, 0x143B10,
0x1441B0, 0x101EC0, 0x14AF60, HandleStageFallThrowMoves and the DOA3 functions above.

## Offscreen buffers and bloom (2026-12-23)

The rule for every stage is STAGE_IMPORT_GUIDE.md section 29. On this stage:

* **Offscreen buffers** (Xbox size x Reflection resolution):
  * None ported.
* **Bloom**: the lower stage only: DOA2U's {div 4, threshold 0.25, TFACTOR 0.25} (Init 0x263020), run by 0x25F280 after the lens flare in slot 5 (0x1BDE00). **Not ported yet** (the lower stage's code is not started).
