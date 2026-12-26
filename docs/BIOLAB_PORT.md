# Biolab (DOA2 Ultimate) as a DOA3 stage: research notes and port spec

Follows [STAGE_IMPORT_GUIDE.md](STAGE_IMPORT_GUIDE.md) and the shape of
[KOKUAN_PORT.md](KOKUAN_PORT.md). This is a research-complete spec. Nothing is
implemented yet. Every DOA2U address here is written to the Ghidra project "DOA2.xbe",
with names prefixed `Biolab_` and plates ending in "doa3-recomp: ...". The project was
saved. Shared functions were not re-plated; see the last section.

## Status

| Step | State | Where |
|---|---|---|
| 1 Files, T: names, DOA3 id, file row | done (rollback.486, shared-core pass): DOA3 id 0x4F, select row 0x12 (singles), dmy.bin bank 32, dip switch Biolab2U, skeleton biolab.c (bl_) with boot returning 0 (the stage stays off until it draws); STAGE_IMPORT_GUIDE.md 22 | doa2u_stage.c `k_stage`, d2s.c `k_g` |
| 2 Ground, walls, floor (converter) | done (rollback.486): k_stage row; host test 2026-12-08: 191 x 205 + the other ground 81 x 87 (LNK section 2); 169 walls (31 cut); dat 104,560; bank 656,472.  | doa2u_stage.c |
| 3 Stage Select row, art, flyby (script 20); reverb rooms 53 / 127; lights, fog | not started | d2s.c |
| 4 Sound: bank (env_BL.wva + footsteps), SE records 178-190 | **blocked**: the bank is over `SE_BANK_MAX`, and the interpreter's limits and view-space emitters need changes (shared core, below) | doa2u_stage.c, d2s.c |
| 5 Stage code: the effect inventory below | **in progress** (2026-12-08): biolab.c ported (StageFx scenery, texture animation, console blink, steam, the three ambient arc kinds, Events A / B with particles and fog flashes, shocks, tanks without refraction, extra-effect passes, footsteps); compiles; `bl_boot` returns 1. Not yet seen in game (no disc data on this machine): hand-test checklist below. Left out: E15, E18, E19, E20 (waiting for the engine's refraction / glow-rect APIs), E23 and E17's vertex wobble (cutscene 7 only), E25, E26, the screen flash | biolab.c |
| 6 Danger walls: the electrified pillars and wall panels | visuals done (E9 / E10: the bolt shape is an approximation, see the inventory); the reaction and damage are DOA3's (rule: gameplay defers to DOA3); the danger KO done (rollback.493): DOA2U's 0x87D22C = 2 in the flashes A / B (0x172D04 / 0x173024) and the shock arcs' glow (0x173189) is `d2s_danger_ko()` (DOA3's 0x5A25DC) in `flash_draw` / `shocks_draw` (STAGE_IMPORT_GUIDE.md 27.3) | biolab.c |
| 7 Move-dependent boundary (0x105380 Biolab case) | decided (user rule: DOA2U's data into DOA3's 0xAA8C0); **core need**: `case 0x18: *va = 0x440CB8u; *n = 1u; break;` in `move_bounds_src` (d2s.c says "none here"). Caveat: DOA2U applies the set at match level 1 only, DOA3's air-throw lists would apply it to every air throw | d2s.c `move_bounds_src` |
| 8 Replays | redone 2026-12-22 (section 6): `bl_replay` keeps each record's last Event A / B, shock and tank push (serial, age, place / sources / signs) and the KO replay steps or rebuilds the effects from the played record; the k_g row names it, and the core's save now runs (d2s.c `d2s_replay_save`). Compiles; not yet seen in game | biolab.c |
| 9 Online | off | |

---

### Core needs (biolab.c, 2026-12-08)

1. Done: the `k_g` row 0x12 (d2s.c) names `bl_event`, `bl_fog` and `bl_replay`.
2. `move_bounds_src`: `case 0x18: *va = 0x440CB8u; *n = 1u; break;` (caveat in step 7).
3. A glow limited to a screen rect (Biolab_Glow 0x178D20: target {div 4, threshold 0.25, tfactor 1.0}, the rect of a 4.326 x 2.163 billboard at stage (9.93, 4.96, 1.51) from 0x275E70 with +-0x14 px margins, only while object 0x94's sphere is visible).
4. The refraction / liquid family 0x27FFC0-0x281B00 as a host pass (E14 / E15 / E18 / E20).
5. The screen flash: DOA2U's 0x281B00 sets the next frame's D3DDevice_Clear colour (0xFF000000 | v * 0x10101, v from 0xE20B1C / 0xE1CBE4; biolab.c keeps it in `s_eva.scr` / `s_evb.scr`).
6. A StopStageSE(1, emitters) for the training modes (E29).
7. d2s_fx stagefx: a sort callback that sees the buckets (biolab.c rebuilds Biolab_SortTransparents' order after the update) and an effects render list (the bursts queue up to 520 objects into DOA3's last list).

### Hand-test checklist (Biolab2U dip switch on, DOA3_SINGLE_WINDOW=0, Logging=1)

1. Boot log: `[BIOLAB] ready: pillars (...), arc bow 0.70, tank matrices ok`; no `scenery list: callback ... not ported` lines once in the stage.
2. Stage Select: Biolab in the singles list; the reel shows the lab (scenery, console screens animating, steam at both pillars, no arcs, no bursts).
3. Fight: the walls and pillars fade when they hide a fighter; consoles blink; ambient arcs on the pillars, between the wall panels and on the grating floor (not near the camera); the three tanks show glass and liquid at the right places (compare a real-Xbox capture).
4. Splat a fighter into a plain wall: white flash sprite, sparks, ceiling debris and dust falling, fog goes white then back, SE 189; into a 0x1F wall also SE 187.
5. Slam a fighter on the grating (away from the pillars): sparks, flash, fog flash, SE 189; on the plain floor: nothing.
6. Hit a fighter into a pillar (within 3.0): bolts from the electrodes to the body for ~40 frames, SE 188, steam and ambient arcs stop while it lasts; into a wall panel: the same from the panel.
7. Footsteps: grating vs near the pillars vs plain floor sound different.
8. KO replay (section 6, "Test"): every burst, shock and tank wobble of the replayed part shows at its frame, the pieces flying as in the fight; one that started before the replay's first frame is already under way; a slowed or rewound replay moves them with the records; pause: everything freezes; round restart clears every effect.
9. Tanks: bubbles rise in all three; a splat next to a tank wobbles its glass (height and tilt) and settles.
10. Frame rate with both events at once; no missing fighters (the last list's budget).

## 1. Identity

| | |
|---|---|
| STAGE_ID | `STAGE_ID_BIOLAB` 0x18 (one stage id, no linked tier) |
| Files | `StageFileIDs` 712 / 713 = datahdd.afs (partition 1) **174 / 175**: `stage_BL.xpr` 5,533,696 bytes, `sBL_dat.bin` **105,472 bytes (0x19C00)**, well under the 0x48000 limit (guide 5) |
| Ambience | `env_BL.wva`, datahdd.afs 399, **569,424 bytes**, 17 waves (8 and 9 empty; wave 0 a 3.56 s stereo loop; wave 12 stereo, 96,768 bytes) |
| Areas | **one**. `SubStageID` is always 0; `SetupFloorAndWalls` 0x143B10 has a single case. No companion stage, no transitions |
| Callbacks | `StageDrawFuncTables[0x18]` (0x6E2F78 + 0x18 * 4) -> 0x6EDEEC: `Biolab_Init` 0x178DF0, `Biolab_UpdateAndDraw` 0x17A510, `Biolab_Lifecycle` 0x176270 |
| Code | 0x16D120-0x17A9FF: 132 functions reached from the three callbacks (all named `Biolab_*` in Ghidra, except the shared `StageMath_RotateXZ` 0x16FEA0). Neighbours: Island ends at 0x16D0xx; `CutsceneTinaPoster` (stage 0x17) starts at 0x17AA00 |
| Props | none: 0x6E3360 + 0x18 * 4 = 0 (checked at the right base, rollback.486; the second system 0x6E3480 is 0 too) |
| Footsteps | `StageSurfaceSE_Biolab` 0x16FF00 (from `GetStageSurfaceType` 0x14A4C0): surfaces 0, 3, 4 (section 3) |
| Reverb | rooms **53 / 127** (slow motion), 0x6E3128 + 0x18 * 8 |
| Lights / fog rows | stage lights 0x6CB9F8 (0x6C9BF8 + 0x18 * 0x140), fog 0x6C9618 (0x6C9318 + 0x18 * 0x20), fighter lights in fights 0x6D12B8, in win poses 0x6D6B78. The stage also changes fog and lights at run time (section 4, E11 / E12 / E14) |
| Flyby | 0x63FC90 + 0x18 * 8 -> list 0x63FC38, count 1: **script 20** (u16 at 0x63FC38) |
| Stage SE row | 0x7AD248 + 0x18 * 12 = {9, 13, 13} -> records **178-190** (13), emitters **240-261** (22) |
| Static initialisers | CRT initialisers fill Biolab tables at boot. They are not in the XBE's data, so the port must reproduce them from DOA2.xbe (Koku An's 0x343510 is the precedent): 0x342C40 (0xE21240 = 0.7), **0x342C60** (the 8 wall-panel points at 0x6EF7D8, which read as zeros in the file), 0x342DF0-0x343058 (water-grid constants 0xE21310-0xE2137C). The scratch scanner `sinit.py` replays their `movss` / `mov` stores |

### The dat

`sBL_dat.bin` has a section table with 4 slots: 0x10, 0x17BB8, 0, 0.

* **Section 0** (base 0x10) is the ground table, laid out as Yozakura's (both grounds in one
  section): main ground grid +0x18, wall vertices +0x13200, wall definitions +0x139EC;
  other ground grid +0x13F34, wall vertices +0x17644, wall definitions +0x17980.
* **Section 1** (0x17BB8, 8,248 bytes) starts with count 21 and offsets (104, 504, 856,
  ...). Its use is **unknown**. No Biolab function reads stage data: `GetStageData`
  0x2650B0's callers do not include Biolab code. Copy it through as LNK section 1.

---

## 2. Stage Select

* **Row.** DOA2U select row 5: 0x6E231C (0x6E22A4 + 5 * 0x18). +0x0 u32 0x0005002E, +0x4
  (100, 100), +0x8 0x11, +0xC 0 (random flag), **+0xD / +0xE / +0xF = 0x18 / 0x18 / 0x18**
  (no variations), name sprite **0x50039** (+0x10), preview **0x50019** (+0x14).
* **Category: singles only.** DOA2U decides it in `FUN_001357A0`, which calls
  `SetupSelectionIDArraySpan` 0x1354A0. In Tag Battle (`IsTagBattle` 0x87D49D) or Team
  Battle (`GameModes::NextMode`) it uses span 1. Otherwise it uses span 2. The spans are
  `{first entry, count}` byte pairs at 0x6E22A4 + 2 * span: span 1 is {0x10, 5} (entries
  16-20: stages 0x09, 0x38, 0x37, 0x33, 0x36) and span 2 is {0, 0x15} (entries 0-20).
  Random (0x15) is appended. Biolab is entry 5, so it appears in single fights only, not in
  Tag or Team. Ids are read by `GetStageIDFromEntrySolo` 0x135540 (`0x6E22B1 + entry * 0x18
  + variation`) and `FUN_00135580`. Port: add the row to DOA3's singles list only (guide
  10.5), as Yozakura and Koku An do (`dip_on` in d2s.c needs a `DIP_BIOLAB_STAGE`).
* **Flyby.** Script 20 from list 0x63FC38. `stage_select_flyby` in d2s.c handles it
  generically once the stage is in `k_g` / `k_stage`.
* **The menu scroll** (DOA2U `StageScrollTask` 0x69E80). The stage draws with the same
  UpdateAndDraw. `FUN_00264F70` returns 1 on the title, on the main menu (when
  `FUN_002A8960` is 0) and in attract when 0x87D25A == 2. Under that gate these stop:
  * the ambient arcs: pillars 0x176560, wall panels 0x170690, floor 0x1771E0;
  * the console blink timer 0x175220;
  * both events (0x1796F0, 0x179830; they also test the state directly);
  * the hit arcs (0x178010, 0x178660).

  Still running in the scroll: the steam / bubbles, the tank water wave, the tank bubbles,
  the light flicker, the texture animations, the console lights (their blink stays at its
  reset phase), the tanks' refraction, and the glow. In the reel, the scenery fade list
  (0x6EE2E0, drawn by 0x2652F0) must not fade by fighter occlusion (guide 10.4). Check
  what 0x2652F0 does when no fighter is shown.

---

## 3. Ground

`SetupFloorAndWalls` 0x143B10 case 0x18 -> **`SetupGround_Biolab` 0x1417E0** (renamed;
body 0x1417E0-0x141950, length 0x171: straight-line constant stores, replayable by
`doa2u_stage_ground`).

| | Main ground (`Ground::Data` 0xE0D690) | Other ground (`Ground::OtherData` 0xE0D668) |
|---|---|---|
| Cell, ref y | 0.25, -0.524 | 0.25, 4.0 |
| x, z | -29..18.5, -16.5..34.5 (191 x 205) | -14.75..5.25, -3.5..18 (81 x 87) |
| Walls | 169 (0xA9) | 69 (0x45) |
| Floor values | **0** (1,183 cells, x -12.75..3.25, z -2..15.75), **8** (1,488 cells, x -10.5..0.75, z -2.25..15.5), 15 outside (36,484) | 10 (2,065), 13 (1,603), 14 (686), 15 (2,693); all at height 5.0 |
| Wall types | 0x12 x98, 0x14 x22, 0x1A x16, 0x1F x9, 0xFE x24 | 0xD x56, 0xE x13 (floor edges, not walls) |

**The arena** is small and irregular: about 16 x 18. The floor is flat (1.00-1.20). It
has holes of value 15 inside it, which are the tank and pillar footprints. Their walls
surround them: the tanks are at (-7.78, 5.29), (-7.72, 10.45) and (-3.29, 7.85), and the
pillars at (-6.63, -0.43) and (-3.5, 14.5).

**Floor mapping (guide 8.3), by behaviour:**

* DOA2U **8** is the metal grating. It is not slippery: 0x104AE0 slips on 5 / 6 / 9 only.
  Kept as 8 it would splat fighters in the open in DOA3 (0x93210). Map it to **DOA3 0**.
  Keep DOA2U's 8 in `s_floor2u` for:
  * the footsteps: `StageSurfaceSE_Biolab` gives 3 within 3.53 of a pillar (sqrt 12.46 at
    0x44326C, centres 0x6EEB40) and 4 elsewhere;
  * `Biolab_IsOnArcFloor` 0x175CD0 (surface 4), which gates the floor arcs and the
    floor-slam event.
* DOA2U **0** -> DOA3 0. On 0, `StageSurfaceSE_Biolab` returns 0.
* DOA2U **15** -> DOA3 8 (outside).
* There are no slip, damage or fall-edge values.

**Wall mapping (guide 8.4):**

* **0x12** (98 walls, the room's walls and the tank and console bases): full splat ->
  DOA3 10.
* **0x14** (22 walls: around both pillars, walls 13-18 / 96-101 / 151; and the left wall
  panels at x -10.6..-12.8, z 3..11, walls 85-94). Their vertex tops are 3.31 over floor
  1.0, so they are full walls; map them with CUT (all full) -> 10. These are the
  **electrified walls**. DOA2U's `IsFallOverWallType` 0x102480 makes a hit into them
  WallSplatState 4. Biolab is in `FUN_00101B10`'s group, so state 4 is kept and does not
  become a fall. The host must still tell these walls apart (section 5).
* **0x1F** (9 walls: (-0.43, 11.4..12.7), (0.56..0.65, 8.8..9.5), (-8.3..-10.6,
  11.3..16.2), (-0.93..0.7, -2.29)). Tops are 3.31 / 3.42, so they are full walls -> CUT
  -> 10. A splat on them fires SE record 187 (section 4, E13), so the host must tell these
  apart too.
* **0x1A** (16 walls, at x 1.4..3.75, z -0.5..6.8 and around (-8, 16)): always low ->
  DOA3 0x14.
* **0xFE**: kept.

**The other ground** (y 5.0, values 10 / 13 / 14, edges 0xD / 0xE around the tanks) sits
above the whole room at the tanks' tops. No Biolab function reads it. Whether DOA2U's
shared floor code uses it on this stage is **unknown** (guide 21, the same open question
as Yozakura's bridge). Convert it as LNK section 6 and do not hand it to DOA3.

---

## 4. Effect inventory

Rows run from the stage's three callbacks down to the shared engine. "Fight" means it also
runs in the menu scroll unless noted (section 2). Every function named here is a
`Biolab_*` in Ghidra unless it is listed as shared.

| # | Effect | DOA2U functions / tables | When | Proposed DOA3 / host mechanism | Status |
|---|---|---|---|---|---|
| E1 | Scenery: opaque list and 31-entry fade list, transparent sort | `Biolab_Init` registers 0x6EE2E0 (31 x 0x38) via shared 0x2647B0 (with 0x6EE9C0, 0xD); UpdateAndDraw: 0x2677D0(`Biolab_SortTransparents` 0x1758D0), 0x265490(0x6EDEF8), 0x266E50(1), 0x2652F0(0x6EE2A0 / 0x6EE3F8); hidden groups in Init (SetXPRObjectRenderFlags 0x30, 0x27, 0x90-0x93, 0x46-0x4F, 0xC9, 0x31, 0x33, 0x34) | fight + scroll | d2s scenery-list draw as Koku An's (same shared engine); per-material blend / alpha test / z write from the list entries (rule 9, still to dump) | done: d2s_fx stagefx with the entries' Init writes, Biolab's sort rebuilt after the update (fx_order), the callbacks of the lists (fx_call) |
| E2 | Texture animations | shared 0x286330 on objects at +0x240..0x24C, 15-frame cycle 0x6EEA28, texture array 0xEAAD20 | fight + scroll | host: swap the object's texture each frame (Yozakura's 0x286620 helper is the precedent) | done (texanim) |
| E3 | Console lights, blinking | `Biolab_DrawConsoleLights` 0x175300 (scenery list callback at 0x6EDF34): objects 0x6D / 0x6E / 0xA7 (unless busy), 0xA2, 0xA5, 0x36, 0x97, 0x60, 0x6A, 0x68 with render state 0x40304 = 1; additive (SetBlendFunc 0x302, 1) 0x8E and 0x33 blinking; `Biolab_BlinkTimer_Update` 0x175220 (periods 0x44321C / 0x44322C) | fight; blink frozen in scroll | biolab.c draw + timer | done (draw_console, blink_update) |
| E4 | Light flicker | `Biolab_LightFlicker` 0x16EA30 (0.8-1.0 random, 10-frame fade) | fight + scroll | biolab.c, the stage lights | done (flicker_one on the flash sprites and the shock lights; they gate the busy flag and the snap of the fades, 0x16F5A0) |
| E5 | Steam / bubbles around the pillars | `Biolab_Steam_Update` 0x1701A0 / `_Step` 0x16FFD0 (2 x 96), `_Draw` 0x16D120 (objects 0xB9-0xBB, 0x6EEBD0), `_PreRoll` 0x176400 (200 steps) | fight + scroll | biolab.c particles, late pass (`late` in k_g) | done (steam_*), drawn in the extra pass by entry 10 / 11 |
| E6 | Ambient pillar arcs | `Biolab_PillarAmbientArcs_Update` 0x176890 / `_Spawn` 0x176560: 5 electrodes per pillar (radius 1.75, y +2.078, angles 0x6EEBD8), camera 4+ away (0xE20AB8 from 0x16F6F0), cap 0xE1CB8C < 7, off while busy (0xE20AD0, 0x16F470); drawn by 0x1705A0 / 0x16D300 with the shared bolt 0x2DC70 | fight only | biolab.c arcs; port 0x2DC70's bolt or draw it host-side | done (pillar_arcs_*, the bolt 0x2DC70 ported: bolt / bolt_seg / arc_ends) |
| E7 | Ambient wall-panel arcs | `Biolab_PanelAmbientArcs_Update` 0x176DF0 / `_Spawn` 0x170690: between consecutive points of 2 groups of 4 (0x6EF7D8, **static initialiser 0x342C60**); centres 0xE1D498; draw 0x170910 | fight only | biolab.c; reproduce 0x342C60 | done (panel_arcs_*, 0x342C60 replayed) |
| E8 | Floor arcs | `Biolab_FloorArcs_Update` 0x1776A0 / `_Spawn` 0x1771E0 (1 in 5 frames, 6 entries 0x6EF280, surface 4 only via 0x175CD0; also calls 0x168780); draw 0x170B20 | fight only | biolab.c; surface from `s_floor2u` | done (farcs_*) |
| E9 | Pillar shock on a hit | `Biolab_FlagShockedFighters` 0x1729D0 -> `Biolab_PillarShockArcs` 0x178010: within 3.0 of the nearest pillar, 8 arcs to random bones (BoneWorldPositions 0x8793F0 + f * 0x200) for 40 frames, SE record **188** (0xBC); draw 0x179960 | fight only | trigger: section 5 (electrified-wall splat); bones from DOA3's skeleton (first 15 bone ids shared, guide) | done, approximate: trigger on a splat / wall slam / over-wall edge into a DOA2U 0x14 wall; light, SE 188, 2 x 4 bolts to random bones for 40 frames; the bolt path of 0x179960 is approximated (random bows), the pillar sparks 0x16E680 / 0x16E930 are left out |
| E10 | Wall-panel shock on a hit | `Biolab_PanelShockArcs` 0x178660 -> 0x173690: arcs from the nearest panel group to a flagged fighter not taken by the pillars, SE **188**; draw 0x178610 / 0x173300 / 0x173170. No distance gate was seen in 0x178660, so check it before porting | fight only | as E9 | done, approximate: as E9 from the 2 nearest panel points |
| E11 | Event A: the splat burst | `Biolab_SplatEvent_Update` 0x1796F0 -> `_Start` 0x177AD0 -> `_Spawn` 0x177A30 at bone 0: 200 burst (0x171950), 10 (0x171CB0), 60 ceiling debris (0x170E50, y 3.7, gravity 0xE1EAF4), 10 (0x171290), 50 dust (0x171460), flash 0x172BB0 / 0x172CD0 (object 0xC9), fog flash (0x16D810 -> fog 0x6EEC40 by 0xE20B18), screen flash 0x170BA0 -> shared 0x281B00, SE record **189** (0xBD) | fight only | trigger on DOA3 **Player +0x40 turning 1** (DOA2U fires it on GroundSlamType 3, which DOA3's motions never set: the Yozakura precedent); particles + fog + screen flash host-side | done: trigger on Player +0x40 turning 1 (not into a 0x14 wall); sparks, ceiling debris, motes, dust, flash sprite, fog flash, SE 189. Left out: Burst2 (0x171CB0, never drawn in DOA2U), the debris trail (0xE1AC28, never drawn), the screen flash (core need: it is the next frame's clear colour) |
| E12 | Event B: the floor-slam burst | `Biolab_SlamEvent_Update` 0x179830 -> `_Start` 0x177DB0 -> `_Spawn` 0x177D10: 0x171950, 0x171CB0, 70 sparks y 0.6 (0x171EF0), flash 0x172ED0 / 0x172FF0, fog flash (0x16DF20 by 0xE1CBE0), SE **189** | fight only | trigger: DOA3 Player +0x62 (DOA3's GroundSlamType, set from the hit table at 0x9A6E0) == 1 / 4 over DOA2U floor 8 away from a pillar, **if** DOA3 sets those values (open question); otherwise a DOA3 ground-bound state over that floor | done: trigger on +0x62 turning 1 / 4 over surface 4; sparks, slam sparks, flash, fog flash, SE 189. Screen flash as E11 |
| E13 | Wall event SE on 0x1F walls | `Biolab_OnWallEvent` 0x16F780 (shared 0x14A380 case 0x18, called from `ProcessWallSplatAndSlamEffects` 0x107B60 when a WallSplatState 1 splat with the impact pending hits a 0x1F / 0x20 wall with no prop): SE record **187** (0xBB) at the fighter, 0xE1D358 / 0xE1D354 (10 frames); replay `Biolab_TrackWallEventForReplay` 0x175470 / 0x16F430 | fight only | trigger on Player +0x40 turning 1 when the hit wall is a DOA2U 0x1F (host wall-type lookup, section 5) | done (ev_take: SE 187 on a splat into DOA2U 0x1F / 0x20, 10-frame guard) |
| E14 | The tanks: glass, lights, liquid with refraction | `Biolab_DrawTank` 0x179E20 per tank (objects 0x6EECC8, liquid 0x6EECD8, scroll 0x6EECD0 via 0x16EBC0, extras 0x6EECE0): sphere test, glass `Biolab_DrawTankGlass` 0x1788A0 with lights 0x6EED50 (`Biolab_SetTankLights` 0x175BD0), **refraction / liquid pass** (shared 0x280330, 0x2811E0(callback 0x173B10), 0x2813B0 256 / 512, 0x2807F0, 0x281370, 0x280F80, 0x281400), fog override 0x6EEC60 (end lerp 0x6EEC88..0x6EEC8C), deferred render states 0x6EF85C, DrawEffectObject, inner draw 0x16F050 / 0x16FCC0; Lifecycle: post-fx shaders 0x273F80, liquid setup 0x27FFC0(slot, 0x6EEB60) | fight + scroll | **largest item**: a host port of the 0x27FFC0-0x281B00 liquid / refraction family (render to a target, sample it through the liquid), its target scaled by Reflection resolution as any guest target (guide section 29) | partial: glass 0x38 at the tank matrices (static initialiser 0x342B30 read from its PUSH immediates), liquid under the tank fog (end lerped by the flashes), front object; no refraction (core / host need: the 0x27FFC0 family), no deferred render states 0x6EF85C |
| E15 | Tank water surface | `Biolab_TankWater_Update` 0x1746B0 / `_Step` 0x16EC90 (11 x 11 wave, grid 0x6EECE8, constants from initialisers 0x342DF0-0x343058, a drop every 3 frames), links `Biolab_TankWater_BuildLinks` 0x174110 (objects 0x16 / 0x13), VB write 0x16EDF0 | fight + scroll | biolab.c, writes the objects' vertex buffers (DOA3 VB lock) | left out (with E14's refraction) |
| E16 | Tank bubbles | `Biolab_TankBubbles_Update` 0x178A70 / `_Step` 0x174B70 (12 per tank) | fight + scroll | biolab.c particles | done (bubbles_*: 12 a tank from the vents 0x6EED08, point sprites with 0x6EECEC's parameters, texture 0) |
| E17 | Tank wobble on a splat | `Biolab_TankWobble_Update` 0x174E10 / `_Step` 0x16F2C0: spring when a fighter with WallSplatState 1 is within 1.0 (xz) of a tank; VB writes 0x16F940 / 0x16FAC0 via 0x16FB70 | fight only | trigger on Player +0x40 == 1 within 1.0 of a tank | done for fights (wobble_*: the glass's height and X / Z tilt springs, kicked by Player +0x40 == 1 within 1.0; replayed via byte 2). The vertex-buffer wobble 0x16FB70 runs only in cutscene 7 (the occupant scene): left out with E26 |
| E18 | Tank screen rects / UV ripple | `Biolab_Tanks_ScreenRects` 0x178790 / 0x173C80 (tanks 0x6EEA48), 3-slot ripple timer; shared 0x27FFB0 | fight + scroll | with E14 | left out (with E14) |
| E19 | Glow | `Biolab_Glow` 0x178D20: `ApplyStageGlow` 0x276830 at (9.93, 3.96, 1.51) when visible (shared 0x275E70 / 0x2768A0) | fight + scroll | host glow (d3d8_post_glow.c) as other stages | left out: **core need**, a glow limited to a screen rect (d2s_fx_glow has no rect; a full-frame glow would be wrong) |
| E20 | Downsampled stage target | `Biolab_Init`: `StageSlot_InitDownsampleTarget` 0x276180 (`InitFullResTarget` 0x2761A0 in cutscenes 7 / 0xC) | fight + scroll | with E14 / E19 (the refraction samples it) | left out (with E14 / E19) |
| E21 | Stage matrix, billboard, draw order | world + (0, 1, 0) at 0xE1D370; billboard 0xE165B0; `Biolab_UpdateDrawOrder` 0x16D240; `Biolab_UpdateCameraState` 0x16F5A0 | fight + scroll | biolab.c internal | done (s_stage, s_bill, s_cam_d2, camera_state; UpdateDrawOrder 0x16D240's flags not needed by the host order) |
| E22 | Extra-effect passes | `SetExtraEffectFunc` slot 1 = `Biolab_ExtraEffectPass1` 0x17A420, slot 3 = `Biolab_ExtraEffectPass3` 0x17A470, both through `Biolab_DrawExtraEntry` 0x17A220 (cases 2-4 tanks, 6 / 7 panel arcs, 10 / 11 pillars, 0x18 bursts, 0x19-0x1E floor arcs) | fight + scroll | d2s `late` hook (Koku An's nk_late) | done: extra_entries(1), (0) in the sorted order, queued into the last list (fx_put, budget 520 objects a frame) |
| E23 | Vertex snapshots | `Biolab_SnapshotVertices` 0x16F8D0 (objects 0x5A-0x5C), Lifecycle 1 | load | biolab.c boot (host allocations at boot, not the XPR buffer) | left out: the snapshots feed only the cutscene-7 vertex-buffer wobble (0x16FB70 from DrawTank under cutscene 7), which is left out with E26 |
| E24 | Ambience and random one-shots | SE record 178 (loop set; emitter 240 0x4000 at (9.318, 2.22, 1.505)), 179-186 (random one-shots, op 4) over emitters 241-261 (0x4001-0x4007 machinery, 0x400A-0x4010) | fight + scroll | d2s SE interpreter. **Needs** SE_RECS >= 13, SE_EMS >= 22, view-space emitters (258 / 259, L / R at +-2), and a bank over 0x36000 | core (d2s SE interpreter) |
| E25 | Cutscene volume SE | record 190 (0xBE), cutscene checks for 0x2C / 0x47 | cutscene only | left out | left out (cutscene only) |
| E26 | Tank occupant | `Biolab_TankOccupant_Update` 0x1747F0 / `_Step` 0x16EF50 (cutscenes 7 / 0xC: 0xC5710(0x18), 0xF1B30, moves 0x316 / 0x400 / 0x401) | cutscene only | left out | left out (cutscene only) |
| E27 | Footsteps | `StageSurfaceSE_Biolab` 0x16FF00 | fight | `k_stage.surf` {0, 3, 4}; `k_g.surface` = biolab surface from `s_floor2u` | done (bl_surface) |
| E28 | Reverb, fog, lights | rooms 53 / 127; table rows (section 1) | fight + scroll | d2s generic (`area_rooms` 0) | core (generic rows) |
| E29 | Training modes stop emitters | Init: StopStageSE(1, 0x100-0x104) = emitters 256-260 | training | biolab.c on Init in DOA3's training modes | left out: needs a core StopStageSE (training modes) |

**Reflections:** none. The call tree never reaches the mirror code (0x279D60, 0x27A760,
0x278720), so d2s_mirror.c is not needed.

**Transparencies (rule 9).** The particles, arcs and flashes use `SetBlendFunc(0x302, 1)`
(additive) and restore (0x302, 0x303). The console pass sets render state 0x40304 = 1
around its draws (find its D3DRS name before porting). Each scenery-list entry (0x6EE2E0,
0x38 bytes) carries its own blend; dump them when E1 is ported.

**Count:** 29 rows. 26 are needed in fights; 3 are cutscene-only or training-only and left
out or trivial.

---

## 5. Interaction rules and danger zones

**Survey (guide 11.1).** DOA2U's gen was grepped for the stage read (`0x87CFA4` indexed
by `MEM8(0x8783A9)`): 193 functions. All were decompiled in Ghidra and searched for
`STAGE_ID_BIOLAB` / 0x18. The hits:

1. **`FUN_00063C70`** (from `FUN_00065050`, Tengu's effect objects): on White Storm lower
   or Biolab, Tengu's 11 effect objects get `SetXPRObjectRenderFlags(.., 1, 1)`. DOA3 has
   no Tengu: **not applicable**.
2. **`ProcessWallSplatAndSlamEffects` 0x107B60** (DOA3 0xA8B10):
   * GroundSlamType 1 / 4 is kept on Biolab only when `Biolab_IsOnArcFloor`(pos) is true
     (E12);
   * GroundSlamType 3 is kept on Biolab (cleared on every other stage) and drives E11;
   * GroundSlamType 2: Biolab is in **`FUN_00101B10`**'s group (2, 9, 0xD, 0x14, **0x18**,
     0x1F, 0x21, 0x25, 0x29, 0x2A, 0x31, 0x33, 0x38; 5 in SubStageID 1). There
     GroundSlamType 2 is kept only when the nearest wall is 0x14 / 0x15 / 0x26
     (`FUN_00105030`), and WallSplatState 4 is **kept as 4 with no fall** (it is neither
     `IsStageFallOverWallAllowed` 0x101B80 nor `CheckSecondaryFallOverStage` 0x101C00).
     `Biolab_FlagShockedFighters` 0x1729D0 reads both (E9 / E10);
   * a WallSplatState 1 splat with the impact pending on a 0x1F / 0x20 wall calls the
     stage event 0x14A380 -> `Biolab_OnWallEvent` (E13).
3. **`FUN_0014A380`** (stage event dispatcher) case 0x18 -> `Biolab_OnWallEvent` 0x16F780.
4. **`FUN_0014A4C0`** (`GetStageSurfaceType`) case 0x18 -> `StageSurfaceSE_Biolab`.
5. **`SetupFloorAndWalls` 0x143B10** case 0x18 -> `SetupGround_Biolab`.
6. **`QueryStageBoundaryAndDangerWalls` 0x105380** case 0x18 (below).

Biolab is in none of: `IsStageFallOverWallAllowed` 0x101B80,
`CheckSecondaryFallOverStage` 0x101C00, `FUN_00101C70` (3, 0xD, 0x30, 0x31; 0x13 in
SubStageID 1). There are no fall edges, no damage floors and no stage transitions.

**The danger zone: electrified pillars and wall panels (DOA2U wall type 0x14).**
(2026-12-20: corrected. DOA2U's StartWallSplatReactions 0x107550 gives state 4 the
danger damage, 0xDF38C8 from 0x6A8020, on every stage that keeps it without a fall.
The full walls are now DOA3's 0xC, which does the same: STAGE_IMPORT_GUIDE 27.2. The
shock takes state 4 itself, a slam where DOA2U keeps it (`d2s_slam_wall_kept2u`), and a
plain splat near a 0x14 wall for the low cut pieces.) The old note said DOA2U
has no extra damage of its own here: the shock is the arcs, the SE and the flash, on top
of an ordinary splat. A hit into a 0x14 wall gives WallSplatState 4, which Biolab keeps.
A slam near one keeps GroundSlamType 2. Either one flags the fighter for the pillar or
panel shock (E9 / E10).

The DOA3 counterpart exists, but only for DOA3's own danger stages:

* 0xA8B10 keeps +0x62 == 2 on Iron Hell, Danger Zone, Pancratium, X-Octagon and Aqua
  Palace|5 (the switch at 0xA8B57);
* 0xAA440 is the twin of 0x105030, with DOA3 wall types 0xC / 0xD / 0x18;
* DOA3 has no twin of 0x101B10's "keep state 4": DOA3 state 4 is either approved for the
  over-the-wall fall (0xABAE0 / 0xABB80) or turned to 1.

**Plan:** do not route Biolab through DOA3's state 4. That would need Biolab in 0xABAE0
plus a no-fall path. Instead:

* map DOA2U 0x14 -> DOA3 10 (a normal full splat, which is what DOA2U shows);
* keep DOA2U's wall types host-side (a `s_wall2u` beside `s_floor2u` in doa2u_stage.c,
  plus a `d2s_wall2u_near(x, z, r)` query over the converted segments);
* biolab.c flags a fighter when its Player +0x40 turns 1 and the nearest DOA2U wall
  within about 1.0 is 0x14 (E9 / E10), or 0x1F (E13).

For the slam case, if DOA3's +0x62 == 2 does occur on imported stages, also flag on it
near a 0x14 wall.

**Move-dependent boundary (0x105380 case 0x18).** It applies only when
`GetBoundaryMoveRequirementMatch` 0x10B960 returns exactly 1. That is one set:
`QueryBoundaryPolylines(.., 0x440CB8, 1)` -> points 0x440C80, 7 points from (-3.513,
12.29) to (2.917, 1.727). The line zig-zags across the middle of the room, and a hit
returns type 0x11. Match level 1 tests list 1 at 0x6AC84C: character 4 kind 10 move
0x197, character 0xD kind 11 move 0x186, character 9 kind 10 move 0x134. Levels 2 / 3
have **no set** on Biolab.

* Under the user's rule (guide 8.6: take the group for levels 2 / 3), **Biolab gets no
  move boundary**, so `move_bounds_src` needs no case.
* The alternative is to port the level-1 set to DOA3's Tao case (both DOA3 lists, 0x2D2F40
  / 0x2D2F90). DOA3's lists hold its own counterparts of two of the list-1 moves: character
  9 kind 10 move 0x190, character 0xD kind 11 move 0x1A8 / kind 10 0x19C. But the Tao case
  tests every air throw in both lists, so the set would stop throws that DOA2U lets
  through.
* **Recommendation:** follow the rule (no set) and confirm with the user. The coordinator
  pointed this case out.

---

## 6. Replays

### 6.1 DOA2U (Ghidra, DOA2.xbe)

Each ReplayData record keeps Biolab's one-shot effects as "started lately" flags:

* +0x44 / +0x46: the shocked fighters, pillars / wall panels (`Biolab_FlagShockedFighters`
  0x1729D0 from 0x178010 / 0x178660): 1 while flagged or within 3 frames of the 40-frame start;
* +0x48: Events A (bits 0-1) and B (bits 2-3): the fighter while the event is 0-3 frames old,
  else 2 (`Biolab_SplatEvent_Start` 0x177AD0, `SlamEvent_Start` 0x177DB0);
* +0x49: the wall event SE's fighter (`Biolab_TrackWallEventForReplay` 0x175470 -> 0x16F430);
* +0x4A: the tanks kicked within 5 frames (bits 0-2, `Biolab_TankWobble_Update` 0x174E10).

The same bytes go to the net state (0xE1CB78, 0xE1CB7D, 0xE1D350). Played forwards
(g_pReplayPlayedRecord 0x8A7EDC), each fires again on its recorded fighter / tank when its
own timer says more than 4 frames since its last start. Played backwards
(g_bReplayPlayingBackwards 0x8A7ED4; `Stage_IsReplayPlayback` 0x18E360 returns 1 only
then) nothing fires and the reset blocks clear every effect each frame: the same blocks
as on StageWork +0x87 (without g_bReplayPlayJumped 0x8A7BE1) and a replay jump
(0x8A7BE1): 0x177AD0 / 0x177DB0 (timers, flashes, bursts, debris, sparks, SE emitter 0x104),
0x17A510 (shock pools 0xE1D3C0, light timers, `Biolab_ResetOnRestart` 0x1732A0, SEs
0x400C-0x400E), 0x175470 (emitter 0x100). The replay's start raises +0x87 (as INTRO,
ResetStageFrameFlags 0x14C280), so the replay starts from a reset stage.

### 6.2 The port (biolab.c, 2026-12-22)

DOA3 replays recorded frames (STAGE_SELECTION_AND_REPLAY.md 5.1); the core keeps
`D2S_REPLAY_BYTES` (32) a record for the stage (`d2s_replay_save` after the stage's update,
`d2s_replay_load` after ReplayPlayFrame) and raises the stage's round reset at the replay's
first played frame (DOA2U's +0x87). DOA3's replay plays a record twice when slowed, and
runs backwards. So instead of DOA2U's "started lately" flags each record keeps the effects'
last start, and the played record gives the state:

* the fight (`events_live`, `shocks_live`, `wobble_live`, after `rec_tick`): the triggers as
  before; a start gets the next serial; Event A / B spawn at bone 0 rounded to mm and draw
  their pieces from their own random stream (`ev_seed`: kind, serial, place), the shocks
  theirs (kind, serial, sources), so a spawn made again throws the same pieces;
* the KO replay (`replay_apply` in `bl_draw`, once a record): a record played again changes
  nothing (the effects move with the records, not the draws); a record 1-8 frames on steps
  the shown state that many frames (`events_frame`, `shocks_frame`, `wobble_frame`), the
  start that happened between at its frame; anything else (the replay's first record, a
  rewind, a jump, a start missed) rebuilds: the group cleared, each effect still going
  (A / B under 200 frames old, shocks under 64, tanks under 255) started again and stepped
  on to its age, the older first (A and B share the sparks and the gravity; the two fighters'
  shocks share the bolts). A burst that began before the replay's first frame is thus
  shown under way, not fired again. No live detection runs in the replay; nothing is
  written to the fighters.
* Stage SEs: DOA3 plays none in its replay (0x596AA5; the core suppresses them), so the
  spawns skip theirs there and the wall SE (+0x49) is not kept.
* The record's first frame arrives before the replay's reset runs (the reset is taken in the
  draw): `stage_init` keeps the fed record, `replay_apply` uses it right after.

Record bytes: 0 = 1 written; Event A: 1 serial, 2 fighter, 3 frames since (saturating at
255), 4-9 place (int16 mm x, y, z); Event B: 10-18 the same; 19-21 / 22-24 fighter 0 / 1's
shock: serial, frames since, sources (`shock_geo`: set | pillar << 1 | first << 2 | second
<< 5); 25-27 the tanks' serial (5 bits) << 3 | push signs; 28-30 their frames since; 31 the
round's frame (mod 256).

Approximations (rebuilds only; a replay played straight on is exact): a rebuilt shock's light
sits at the fighter's bone 0 of the rebuild frame; a tank pushed again while still swinging
swings from its last push alone, and one pushed more than 255 frames before is at rest (its
X tilt would be ~1 degree); the pieces' glow flicker and object picks are drawn anew.

What resets at a new round: `stage_init` (d2s reset point) clears every pool, the flashes and
fog lerps, the springs, the busy flag, the blink and the records' starts.

### 6.3 Test

1. Fight on Biolab (testing build: `DOA3_YOZAKURA_STORY` / `d2s_test()` logs
   `[BIOLAB] replay record frame ...`). In the last ~4 s before the KO: splat the opponent
   into a plain wall (Event A: flash, sparks, ceiling debris, dust, white fog), slam them on
   the grating away from the pillars (Event B), knock them into a pillar or a wall panel
   (shock bolts), and splat them next to a tank (the glass wobbles). Then KO.
2. KO replay: each effect appears at the frame it did in the fight, at the same place, the
   sparks flying the same way; nothing fires twice while the replay plays slowed at its
   start; an effect started just before the replay's first frame is already under way at
   that frame (not missing, not restarted); the tank wobble and the fog flash follow the
   replay's speed.
3. Hold rewind during the replay: the effects run back with it (rebuilt each frame), no
   leftovers, no burst firing again; let go: they play on.
4. Next round: the stage is clean (no leftover pieces, bolts or wobble); the live effects
   still fire as before (SEs 187-189 heard in the fight, none in the replay).

---

## 7. Risks, open questions, implementation plan

### Blockers / shared-core changes

1. **Sound bank too big.** env_BL.wva alone is 569,424 bytes against `SE_BANK_MAX`
   0x36000 (221,184; doa2u_stage.c:716). `build_se_bank` will refuse it. DOA3 loads the
   stage bank into the two stage buffers 0x946320 / 0x97C320 (pointers `A_AUDIO_BUFS`
   0x2D3E80[4] / [5]). `FileIoRoutine` 0x852F1 reads with no size check. Two ways out:
   * relocate the two buffers to host allocations of about 0x90000 (patch the pointers at
     boot, check every reader of 0x946320 / 0x97C320 and their sizes);
   * or trim the bank to the waves the records use. That is not a fix: wave 12 and the
     loops alone are over 0x36000.
2. **SE interpreter limits** (d2s.c:1450): `SE_RECS` 8 -> at least 13, `SE_EMS` 12 -> at
   least 22.
3. **View-space emitters**: d2s.c rejects any emitter with view != 0 (the line with `||
   m->view`). Biolab's 258 / 259 are view-space (L / R at +-2). Add support: position them
   in camera space each frame.
4. **Refraction / liquid post-FX** (E14): a new host module, the biggest piece of work.
5. **DOA2U wall types host-side** (`s_wall2u`, `d2s_wall2u_near`): small, shared, and
   useful to later stages with danger walls (the 0x101B10 group: 2, 9, 0xD, 0x14, 0x1F,
   0x21, 0x25, 0x29, 0x2A, 0x31, 0x33, 0x38).
6. **Static initialisers**: a shared helper that replays DOA2.xbe's CRT `movss` / `mov`
   stores for a given range (Koku An's 0x343510 did it once; make it generic).

### Open questions

* Which GroundSlamType values DOA3 sets at Player +0x62 (DOA3 0x9A6E0 copies hit-table
  byte +0xE when 0x5CD576 is set). Log it in a scripted fight; it decides E12's trigger.
* The other ground at y 5.0 (section 3) and dat section 1 (21 entries): their use is
  unknown.
* `Biolab_PanelShockArcs` 0x178660: no distance gate seen. Confirm before porting, or a
  splat anywhere on a 0x14 wall far from the panels would arc from them. The flag only
  comes from 0x14 hits, so in practice it is the pillars or the panels.
* Render state 0x40304 in `Biolab_DrawConsoleLights`.
* The move boundary: rule (no set) or the level-1 set (section 5).
* Shared 0x168780, called by the floor-arc spawner 0x1771E0: not decompiled.

### Ordered plan

1. **Converter** (doa2u_stage.c `k_stage`):
   * tag "BIOLAB", a free DOA3 id in 0x4E-0x5D (not 0x57 / 0x58), DOA2U 0x18,
     `@2stgBL.xpr` / `@2sBL_dat.bin` / `@2envBL.wva`, select row;
   * area {0x1417E0, 0x171, section 0, block 0, walls {0x12->10, 0x14 CUT, 0x1F CUT,
     0x1A->0x14}, floors {8->0, 15->8}}, LNK section 6 = the other ground;
   * surf {0, 3, 4};
   * add `s_wall2u`.

   Effort: 0.5 day.
2. **d2s.c `k_g` row**: row, env, splat_rec -1 (biolab.c triggers 189 itself), rooms 53
   / 127 (row default), `bl_boot`, `bl_draw`, `bl_surface`, `bl_late`. Add the dip switch
   and the singles list only. Effort: 0.5 day.
3. **Sound** (blockers 1-3): relocate the stage SE buffers, raise the interpreter limits,
   add view-space emitters, and check that records 178-190 parse (ops 16 / 18 / 19 and
   SetVolume 12 in 188 are already ported). Effort: 1-2 days.
4. **biolab.c base**:
   * boot: host allocations replacing Lifecycle's scratch; static initialisers; vertex
     snapshots; water-grid links;
   * reset;
   * per-frame camera distance, busy flag, light flicker, blink timer, console lights;
   * scenery lists (E1-E4, E21-E23).

   Effort: 2 days.
5. **Particles and arcs** (E5-E8): steam, the three ambient arcs and the bolt draw
   (0x2DC70). Effort: 2 days.
6. **Danger-wall interaction** (E9-E13, E17): the triggers from Player +0x40 and
   `d2s_wall2u_near`; pillar and panel shocks; both events with fog and screen flashes;
   the 0x1F SE; the tank wobble. Effort: 2-3 days.
7. **Tanks** (E14-E16, E18-E20): glass and lights, the water wave, bubbles, then the
   refraction / liquid host module and the glow. Effort: 4-6 days.
8. **Stage Select** reel check against DOA2U's scroll, Random, the modes' pools (guide
   10.4-10.6). Effort: 0.5-1 day.
9. Tests (guide 20 checklist). Effort: 1-2 days.

**Total: about 14-19 working days.** The tanks' refraction and the sound-buffer
relocation carry most of the risk.

---

## 8. Shared-function notes for the coordinator

These were not re-plated (shared). Suggested notes for their plates:

* **0x105380** `QueryStageBoundaryAndDangerWalls`, case 0x18: match level exactly 1 (`!=
  true` return), one set at 0x440CB8 -> 0x440C80 (7 points, (-3.513, 12.29)..(2.917,
  1.727)), type 0x11. No set for levels 2 / 3.
* **0x107B60** `ProcessWallSplatAndSlamEffects`: names STAGE_ID_BIOLAB twice (1 / 4 kept
  on `Biolab_IsOnArcFloor`; 3 kept on Biolab). Its 0x101B10 / 0x101C70 calls decide 2 /
  state 4. It calls 0x14A380 for 0x1F / 0x20 splats (-> `Biolab_OnWallEvent`).
* **0x101B10** (unnamed): stages whose WallSplatState 4 is kept with no fall and whose
  GroundSlamType 2 is kept near 0x14 / 0x15 / 0x26 walls (the danger-wall stages): 2, 9,
  0xD, 0x14, 0x18, 0x1F, 0x21, 0x25, 0x29, 0x2A, 0x31, 0x33, 0x38; 5 in SubStageID 1.
  Suggested name `IsDangerWallStage`.
* **0x101C70** (unnamed): 3, 0xD, 0x30, 0x31; 0x13 in SubStageID 1. In 0x107B60 it fires
  the stage event 0x14A380 on GroundSlamType 2 and on state 4.
* **0x105030** (unnamed): 1 when the nearest wall (`FindNearestWallForFighter`) is 0x14 /
  0x15 / 0x26. DOA3 twin 0xAA440 (0xC / 0xD / 0x18).
* **0x14A380** (unnamed): per-stage event dispatcher (`WhiteStormLower_SetStageEventParam`
  etc.); case 0x18 -> `Biolab_OnWallEvent` 0x16F780.
* **0x10B960** `GetBoundaryMoveRequirementMatch`: Biolab tests `== 1`, i.e. list 1
  (0x6AC84C).
* **DOA3 0xA8B10**: the +0x62 == 2 keep switch at 0xA8B57 (Iron Hell, Danger Zone,
  Pancratium, X-Octagon, Aqua Palace|5) with 0xAA440 is DOA3's own counterpart of DOA2U's
  0x101B10 / 0x105030 slam rule. DOA3 has no "keep state 4 without a fall" counterpart.
* **DOA3 0x9A6E0**: sets Player +0x40 and +0x62 from the hit table (0x5CD558 entry
  +0xD / +0xE, the latter only when 0x5CD576 is set). +0x62 is DOA3's GroundSlamType.
* **0x264F70** (unnamed): "is the menu / attract stage scroll" (title; main menu when
  `FUN_002A8960` is 0; attract when 0x87D25A == 2). Stage code uses it to stop fight-only
  effects in the reel. Suggested name `Stage_IsMenuScroll`.
* **0x266850** (unnamed): `TriggerStageSERecordAtFighter(record, fighter)`.
* **0x2647B0** / **0x265490** / **0x2652F0** / **0x266E50** / **0x2677D0** /
  **0x264890**: scenery list register / opaque-list draw (opcodes 0-9) / fade-list draw /
  list pass / sort-with-callback / entry draw.
* **0x27FFC0-0x281B00**: the liquid / refraction post-FX family (setup 0x27FFC0, release
  0x2801E0, passes 0x280330, 0x2807F0, 0x280F80, 0x2811E0, 0x281370, 0x2813B0, 0x281400;
  colour flash 0x281B00).
* **0x275E70** / **0x2768A0**: glow rect / variant beside `ApplyStageGlow` 0x276830.
* **0x286330** / **0x286380** / **0x2863B0** / **0x286590** / **0x286620**: texture / UV
  helpers (0x286620 is already used by yozakura.c).
* **0x2DC70**: the lightning-bolt draw used by all Biolab arcs.
* **0x63C70** (unnamed): Tengu's effect-object flags on White Storm lower / Biolab
  (irrelevant to DOA3).
* **Data**: 0x440CB8 (Biolab's boundary set) and 0x63FC38 (its flyby list) were not
  commented, to avoid clobbering shared tables.

## Offscreen buffers and bloom (2026-12-23)

The rule for every stage is STAGE_IMPORT_GUIDE.md section 29. On this stage:

* **Offscreen buffers** (Xbox size x Reflection resolution):
  * None ported. The tanks' refraction (0x2811E0 family) is left out; when it is ported, its target must follow the rule.
* **Bloom**: DOA2U's {div 4, threshold 0.25, TFACTOR 1.0} inside a screen rect (0x178D20, only while object 0x94 shows). **Not ported yet**: the shared core now has what it needs (`d2s_fx_glow_screen_rect` / `d2s_fx_glow_rect`), `bl_late` does not call it.
