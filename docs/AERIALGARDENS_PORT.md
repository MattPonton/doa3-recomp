# Aerial Gardens (DOA2 Ultimate) as a DOA3 stage: research notes and port spec

Follows [STAGE_IMPORT_GUIDE.md](STAGE_IMPORT_GUIDE.md), the multi-area model of
[KOKUAN_PORT.md](KOKUAN_PORT.md) and the layout of [RAYHOUSE_PORT.md](RAYHOUSE_PORT.md).
This is a research-complete port spec: nothing is implemented. Addresses are DOA2.xbe
(DOA2U) unless marked "DOA3" (Default.xbe, DOA3.1). The DOA2U functions and tables that
belong to this stage only are renamed and commented in Ghidra (list at the end). Their plate
comments end with "doa3-recomp: <plan>".

Aerial Gardens is a **tier pair**, and both tiers have several areas:

* **The upper stage** (DOA2U ids 0x0F by day and 0x01 by night) is a garden on top of a
  tower. Area 0 is a raised round "ring" with a railing; area 1 is the garden around it.
* **The lower stage** (0x10 by day and 0x1A by night; its internal name is "The Water
  Fall") is a waterfall basin about 20 units below. Area 0 is a balcony, area 1 is the
  basin, and a third ground section is used only by a falling-stone effect.

A fighter knocked off the ring lands in the garden, on the same stage. Knocked off the
garden's west or south side, the fighter falls to the lower stage, which is loaded into the
other stage slot. The other fighter jumps after them. In the lower stage, a fighter knocked
off the balcony lands in the basin.

DOA3 has **no** Aerial Gardens. Only leftovers remain (section 1.3), so the port is fully
distinct.

## Status

**2026-12-24, later: the basin's posts and chains** (the user: one post showed, the chains went wild). Three transcription errors in aerialgardens.c, checked against the disassembly:

* **Posts** (0x15A9C0, object 0x42, 9 at 0x6E9E90): the records are 0x18 apart, not 0x20, so only the first was in place. They now stand at the chains' ends.
* **Chains** (0x15E010): a splat's push is added to the sway angles (+0x20 / +0x24); the port added it to their speeds (+0x28 / +0x2C), which swings a chain 9.6 times as far, several times round. Demon's Church's ropes already had it right.
* **Ring railing debris** (0x150130, 31 offsets at 0x6E54B8): 0x18 apart, not 0x10, so the pieces started from the wrong places.

The strides of 16 other object, debris and prop tables in this file were compared with DOA2U's and agree. Tested in scripted basin fights: all 9 posts stand and hold the chains; pushes of 30-70 degrees (from a test hook, as no fight splatted a fighter at the railing) peak at 123 degrees and settle; the ring's and the basin's railings still break in a fall.

**2026-12-24: the railings are half walls** (the user). DOA2U's fall-over walls 0x14 here are low: the ring's railing 1.01 (three pieces of a few centimetres reach 3.65), the balcony's edge 0.54 between its 0x22 posts, the basin's railing 0.7-1.0. They were all DOA3 0x18, which DOA3 takes for a full wall on this stage. Now (guide 8.4, "Low fall-over walls") the low pieces are DOA3 0xD:

* only DOA3's low-wall throws connect; the ordinary ones play as plain throws;
* a hit into them still goes over (state 4), and one that does not gives the low wall's bend over it;
* a low-wall throw goes over the railing (0xABB40), as in DOA2U's 0x106050;
* DOA2U's 0x101CE0 rule for this stage: a throw in DOA3's list 0x2D33A0 (Leon's 0x15D / 0x17D) drops the victim over it, and the stage-fall throws take a railing as an open edge.

Tested in scripted fights: hits over the ring's, balcony's and basin's railings; on the ring, Leon's 0x15D (over it at once), 0x173 (wall throw 0x175, then over it) and 0x181 (refused at the railing, its wall throw 0x15F at the full wall). Not provoked: a stage-fall throw at a railing, and any of the throws on the lower stage (same code).

**2026-12-23: on Stage Select again** (the user): the day upper only; the lower tier is reached by falling, the night ids stay off. Tested: picked from the menu, and a scripted railing fall to the basin.

**2026-12-20, later: off Stage Select again** (the user; `stage_lists` returns D2S_LIST_NONE for it, with every multi-tier stage, so it is in no random pick either). Earlier that day:

**2026-12-20: back on Stage Select** (the lists DOA2U's select table gives it; the user; it was taken off on 2026-12-10). Only the day upper is listed; the lower and both night ids stay off.

**rollback.495 (2026-12-09): the day upper stage is selectable again** (the only multi-tier stage on the lists: `stage_lists` in d2s.c lets `D2S_AERIAL_DAY` through; its lower tier is reached by falling; the night ids stay off, their code is not ported and they draw with `d2s_draw_fallback`). Tested in scripted Story fights (`DOA3_YOZTEST_STAGE=68`, `DOA3_D2S_HIT="200,-26.4,-0.9,-25.4,0.1"`): no crash; a fighter knocked into the ring's railing breaks it, flips over it and falls to the lower stage's basin, and the other fighter jumps down after them and the fight goes on.

* **The railing fall.** Before, DOA3 turned state 4 back into an ordinary splat, because its StartWallSplatReactions 0xA7990 has an over-the-rail case only for its own stages and Koku An. Now the shared `d2s_fall_reaction_row` / `d2s_fall_kept` (d2s.c) give DOA2U's 0x107550 / 0x107B60 behaviour to every imported stage that 0x101B80 approves, Koku An excepted. 0x107550 gives such a stage FallingState FALLING, 30 degrees from the wall, and splat row 2 (Opera and Demon's Church's upper row 1; Suspension Bridge left out). The keep rule is 0x107B60's. They are wired in the 0xA7990 override (recomp_manual.c) and the 0xA8B10 hand edit.
* **Where the railing leads.** All 42 of the ring's railing walls (DOA2U 0x14, DOA3 0x18) lie where GetNextTransitionID 0x1441B0 gives the lower stage (x <= -22.5 or z <= -5.55; it ignores the area). A fall over the railing therefore goes to the lower stage (TIDs 2 / 4 / 5 / 6), as in DOA2U. TID 1 (ring to garden) is for a fall off the ring's east edge.
* **The upper's frame, now in 0x154C10's order:**
  * camera-fade quads (0x14C810 / 0x14F5B0);
  * ring posts (0x151570);
  * swinging baskets with their morph (0x14DCF0 / 0x14DD70 / 0x14DF50 / 0x151EB0);
  * birds with their wing morph, under the lights 0x6E7920 (0x14E290 / 0x153D80 / 0x152410 / 0x152640);
  * fountain and waterfall UV scrolls (0x14CBA0 / 0x14D830) and the waterfalls' draw (0x14D930);
  * the pond's splash rings and drops (Island's system; water at 1.045, 0x1567E0);
  * lantern hits, swing and SE 0x73 (0x150660 / 0x1504B0; the flag comes from the stage event 0x150EC0, i.e. `ag_event` on any slam or splat);
  * ambience records 0x6F-0x72 kept on (0x14F2F0; `d2s_se_resume`). Record 0x75 (sound 0x4016) is the wall splat, triggered from the splat rows (`k_g` rows 0x29 / 0x2B), not on a landing; 0x74 (0x400E) is the railing break;
  * mist (0x151D30 / 0x1518B0 / 0x14DB30), drawn with efc0.xpr's object 81 (`d2s_efc_obj`).
* **rollback.496 (2026-12-10): the lower stage's frame (0x160750) and the upper's 0xA5 wander. Built; not tested in a fight yet.**
  * **Fixes to the shared parts.**
    * The lower's occlusion fades read dat section 2, which holds the stones' ground. They now read section 3 (`occ_fades(..., sec_k)`).
    * The lower's water level was its ground. It is now 1.35 (0x442C4C); the upper's stays 1.045 (0x442BC0).
    * The camera fades, the splash rings and drops, and the mist now take their tables as parameters (`camf_*` base/n, `s_spl`, `AgMistSet`). This lets the lower use its own: 0x6E9250 x 10, ring object 0xBD, drops 0x6EB368, mist boxes 0x6E9600 x 6.
  * **The lower's frame, in 0x160750's order:**
    * arrival tracking (0x15BB60). A fall out of the basin counts in E13EE1. On that frame the broken ropes move to the copy above (0x15ACD0 / 0x15AFF0), and the balcony, pots and mist start again.
    * the 22 occlusion fades and the 10 camera fades (0x15BD70 / 0x15C1A0);
    * the pots (0x160240 / 0x15DCF0 / 0x15DE40 / 0x15AB10 / 0x15DB20). A slam (DOA3 Player +0x62) within 0.5 breaks one: 8 pieces and SE 0x82. DOA2U's AnimDefId tables are left out, because DOA3's animations are not DOA2U's.
    * the balcony (0x15FCE0 / 0x15D580 / 0x15D270). A fall over its edge in area 0 (`ag2_event`, D2S_EV_OVER_WALL) breaks the piece nearest the wall point: 10 pieces, SE 0x7C and rumble.
    * before the first arrival: the upper's railing above (0x15A4F0, without its broken pieces), and 17 arrival pieces when the faller broke it (0x15A580 / 0x15CFD0 / 0x15A7C0).
    * the transition SEs 0x85 / 0x87 (faller) and 0x86 / 0x88 (jumper), with ambience 0x78-0x7B kept on (0x15C610);
    * the falling stones (0x15F200 / 0x15F020 / 0x15B9E0). They bounce on section 2's grid (height scale 256) and burst 1 in 1800 frames, or 1 in 60 while the camera shakes.
    * the basin railing (0x15E010 / 0x15E6F0 / 0x15E960):
      * 14 ropes swayed by the wind;
      * a splat near them sways them, with SE 0x7E;
      * a fall over them breaks the nearest of the first 7: 32 pieces (0x15B230 / 0x15B050 / 0x15ED30 / 0x15B4F0), SE 0x7D and rumble. They are drawn along 0x2DC70's curve as on Demon's Church.
    * the mist (boxes 0x6E9600), the splash rings and drops, and SE 0x83 on a fall into the basin. DOA2U's 0x27F200 is not in DOA3's water module, so this is done host-side.
    * the extra effects:
      * 0: 17 UV scrolls, the morphs 0x159F00 / 0x159FF0, the flicker 0x15CD80, 0x15A2F0;
      * 1: the waterfalls 0x15CB80, mist, rings and drops;
      * 3: the water.
  * **Replay (`ag2_replay`).** It records the balcony piece and its break, the broken ropes and a rope's break, and a pot's break with the 100 pots' state. As in DOA2U, rope and arrival pieces vanish while the replay plays (DOA2U's 0x8A7ED4).
  * **Object 0xA5's wander** (0x1528D0 / 0x153F20 / 0x152CA0 / 0x152B00; `a5_init` / `a5_step`):
    * it flies inside its circle, bouncing off it or turning along it;
    * its pose is damped after it (Core::Math::Damp 0x2ECE0) and banked (DampAngle 0x2ED80, an integer step clamped to [0, 0x71C]);
    * it stops in the replay.
  * **Left out:** a balcony piece's splash in the basin (0x27CFF0 has no DOA3 counterpart), and Bass's throw splash 0x84 (0x27FE10, no DOA3 move).
* **2026-12-20: day stages tested in scripted fights (`DOA3_D2S_HIT`, and `DOA3_D2S_HIT2` for a second fall in the same round; `DOA3_YOZTEST_AREA` now works on tiered stages).**
  * **efc0.xpr.** The core now loads it (`doa2u_efc_xpr` in doa2u_stage.c reads and converts it from datahdd.afs; `d2s_efc_obj` in d2s.c copies it into guest memory and registers its 90 objects, 61 textures and their vertex and index buffers as 0x86F90 / 0x87100 / 0x87310 would, kind 1). The mist draws on both tiers. Downtown's smoke and dust use the same call.
  * **SE trigger queue.** A trigger made while the deferred SE reset is pending (the arrival records 133 / 135 on the transition frame) is queued and replayed after the reset, as in DOA2U's order. 133 / 135 only place the sound; 134 / 136 play 0x4018 after 39 / 49 frames.
  * **Passed:**
    * the gong walls (type 0x1F, #11 / #61): a splat swings the lantern with record 0x73 (0x400D) and the wall splat 0x75 (0x4016);
    * the ring's south-east railing (#110-#119): it breaks with 0x74 and the fighter falls to the garden (TID 1, area 1);
    * the garden to the basin (TID 5), and the whole chain ring, garden, basin in one round;
    * the ring to the lower stage (TIDs 2 / 4), with 0x4018 on arrival;
    * the lower: falling stones (127-129), the balcony break (124, TID 10), the basin splash (131).
  * Railing wall #97 (0x17) is a CUT wall, so no fall goes through it.
* **The water (2026-12-20).** The user: "aerial gardens is missing its water, both in upper and lower levels". The surfaces 0x95 (the upper's pond) and 0x8D (the lower's basin) are DOA2U's reflective water, the shared pass 0x26BD20 / 0x26D610 / 0x26C140 / 0x26D3E0 / 0x26C980 / 0x26CFE0 (Ghidra plates written). Ported as the shared `d2s_rwater` (d2s_mirror.c, d2s.h):
  * Upper: textures 0x2D and 0x90-0xA0, plane 1.0, light (0.74, 0.525, -0.4215), refresh every 10 frames in area 0, else every frame. The reflection (scene 0x14D6F0 as `rw_up_scene`, fighters in area 1) runs in extra effect 0; the surface draws in extra effect 1 at the stage matrix.
  * Lower: textures 0x30 and 0x7B-0x8B, plane 1.3, default params. Both passes run only when the area is not 0 (0x15F950 / 0x159750). Scene 0x15C550 is `rw_low_scene`.
  * Host: marker 0xB6 sends the draws to `nv_bump_draw` (nv2a_pgraph_d3d11.c): it runs the program per vertex with four texture coordinates and the specular colour, then the guest's combiners with BUMPENVMAP stages (`NV2A_TEXMODE_BUMPENV`, `bumpmat` in the combiner constants). V8U8 is R8G8_SNORM. The combiners now honour AB / CD_BLUE_TO_ALPHA (output bits 19 / 18, as xemu's psh.c). Without that, the shader's N.L highlight was 0.
  * The target sits at slot scratch 0 (`D2S_SCRATCH_RWATER`). The upper's xpr leaves 1.2 MB past it, so the old offset 0x200000 got no memory and nothing drew.
  * Debug: `DOA3_RWATER_RED=1` draws the surface solid red. `DOA3_RWATER_VIEW` = 1 shows t1 (the reflection), 2 t3, 3 the final alpha, 4 r0, 5 t0, 6 t1.a.
  * Not yet: DOA2U's fighter draw in the reflection (0x26BC00 / 0x26BC90) skips the parts below the plane and fades the 0.5 above it. Ours draws the fighters whole (`d2s_mirror_fighters`).
* **Falls land where DOA2U puts them (2026-12-20).** The user: "falling points don't work correctly. the characters get warped to incorrect places both in the upper and lower levels". The port only moved DOA3's landing point 0x5CE8CC. The faller kept DOA3's velocity from where the re-base left it, so it flew elsewhere, and the jumper aimed at a point the faller never reached. Now `d2s_landing` ports DOA2U's stage-fall setup 0xF55A0 (5.1): waypoint, target, velocity over DOA3's time to land (0xA3120), facing. The jumper's anchor is the one nearest to the jumper, with the balcony table below y 10 (0x15EF80). Tested in scripted fights (logs: `[AERIAL2] landing:` / `jump anchor:`):
  * TID 4 (ring railing): start (-2.01, 22, 3.5), landing (-2.01, 1.46, -1.56) in 70 frames; the jumper from anchor (0.17, 22.5, 5.75) lands beside it.
  * TID 5 (garden, `DOA3_YOZTEST_STAGE=68 AREA=1 HIT=60,-25,-6.8,-25,-3.5`): start (8, 20.48, 2.75), landing (4, 1.46, 0).
  * TID 8 (basin pit, `STAGE=69 AREA=1 HIT=60,-10.95,-4.94,-11.3,-5.75`): start (9.3, 21.35, 2), landing (0, 1.2, -2.12); the jumper from table 0x6EB298.
  * TID 10 (balcony, `STAGE=69 AREA=0 HIT=60,-3.0,0.6,-3.0,3.5`): DOA3's own landing (DOA2U has none), the jumper from the balcony table.
  * TID 1 (ring to garden): no change, as in DOA2U.
  * TID 7 not provoked (the basin's fall edges take falls to the south-west pit); same code path.
  * Safari and Suspension Bridge's landings now return DOA2U's mode 2. They also get the velocity and facing toward their target. They are not tested; those stages are off the lists.
* **Still open:**
  * The night stages' own code is not ported. Night top UpdateAndDraw 0x159100 reuses some of the day's functions (camera fades, ring posts, baskets, mist) but has about 20 of its own (0x155040-0x158FC0) with its own tables. Night lower 0x166E00 is the same. agn / agn2 still draw `d2s_draw_fallback`.

**Core (rollback.487, STAGE_IMPORT_GUIDE.md 23): built, but multi-tier work is PAUSED (the user, 2026-12-08), and nothing below is tested in a fight.** Built: up to 9 areas, the real area held host-side (`d2s_area`) while the tier byte stays 0 / 1, the per-area height scale (`g_d2s_hscale` in 0xDBE20 / 0xDBFF0 / 0xDC0E0). DOA2U's 0x21 cliff edges can map to DOA3's 0xE stage-fall-throw edge in the AreaDef; the default is off while paused. Multi-area data goes in `D2STiers` through `d2s_tiers_set` (next area, fall damage, landing, scripted fall shots, jump anchors, fall edges, stairs, immediate switch). Ready too: the tier pairs (`D2SStageInfo.lower_id`), with their partner bytes and transition rows built at boot; the night ids' files from datadvd.afs; section 2's scale of 256. Night as a Stage Select variant is only partly there: `d2s_variants_set` stores the ids, and the loader for an other-id variant is not wired.

All four ids share every step unless a cell says otherwise. Nothing is started.

| Step | Upper 0x0F day / 0x01 night | Lower 0x10 day / 0x1A night | Where |
|---|---|---|---|
| 1 Files, T: names, DOA3 ids, file rows | not started; **4 new DOA3 ids** (two tier pairs) | not started; the lower ids must be tier partners of the upper ones (**tier-partner table relocation, selection doc 6.2, is a blocker**) | d2s.c, doa2u_stage.c, rollback |
| 2 Ground, walls, floor (converter) | 2 fighter areas (dat sections 0 and 1) + OtherData (sub 3) | 2 fighter areas (sections 0 and 1) + section 2 (stones only, **HeightScaleFactor 256**) | doa2u_stage.c (k_stage AreaDef) |
| 3 Stage Select, art, flyby, reverb, lights, fog | Select row (day; night as a variant once the variant array is fixed); flyby 0x63FC3C; reverb 43/117 day, 27/101 night | never selectable, no flyby; reverb 44/118 day, 55/129 night | d2s.c |
| 4 Sound: env_AG.wva + SE records | **blocker**: 25 waves, 587,236 bytes (converter allows 16 / 0x36000); 9 records (SE_RECS is 8), 16 emitters (SE_EMS is 12) | 18 records, 26 emitters: same blocker | doa2u_stage.c build_se_bank, d2s.c |
| 5 Stage code effect inventory | day 45 functions (129 KB decompiled), night 56 (136 KB) | day 78 (172 KB), night 82 (178 KB) | new aerialgardens.c |
| 6 Props | 2 colliders (day 0x6E50E4, night 0x6E8244) | none | aerialgardens.c, D2SProps |
| 7 Wall breaks | railing (25 pieces) breaks on a fall-over | balcony (4 pieces) and railing (14 segments, 7 breakable) | aerialgardens.c |
| 8 Danger zones / falls | ring -> garden (same slot); garden -> lower stage (other slot); fall edges; move boundaries | balcony -> basin; fall edges; move boundaries | d2s.c fall_edges / move_bounds_src, 0xA8510 hook |
| 9 Replays | railing break (+0x45), hanging objects (+0x44), area | railing (+0x46), transition SEs (+0x5A-0x5C), balcony break, area | aerialgardens.c, d2s replay ring |
| 10 Online | off (as the other imported stages) | off | |

## 1. Identity

### 1.1 Ids, files, callbacks

| | 0x0F day upper | 0x01 night top | 0x10 day lower | 0x1A night lower |
|---|---|---|---|---|
| Name (DOA2U enum) | AERIAL_GARDENS_DAY_UPPER | AERIAL_GARDENS_NIGHT_TOP | AERIAL_GARDENS_DAY_LOWER | AERIAL_GARDENS_NIGHT_LOWER |
| StageFileIDs 0x693C30 | 708 / 709 | 779 / 780 | 753 / 754 | 781 / 782 |
| Archive entries | datahdd 170 / 171 | datadvd 216 / 217 | datahdd 215 / 216 | datadvd 218 / 219 |
| xpr | stage_AG1D.xpr 6,078,464 | stage_AG1N.xpr 5,912,576 | stage_AG2.xpr 6,264,832 | stage_AG2N.xpr 6,283,264 |
| dat | sAG1D_dat.bin 225,180 (5 sections) | sAG1N_dat.bin 205,328 (5) | sAG2_dat.bin 411,028 (10) | sAG2N_dat.bin 410,948 (10) |
| Draw table (StageDrawFuncTables 0x6E2F78 + id*4, a pointer per stage) | 0x6E4770 | 0x6E8008 | 0x6E9090 | 0x6EB3A0 |
| Init | 0x154AF0 | 0x158A90 | 0x1605A0 | 0x166C50 |
| UpdateAndDraw | 0x154C10 | 0x159100 | 0x160750 | 0x166E00 |
| Lifecycle (msg 1 set-up, msg 2 StageSlot_ReleaseShaders) | 0x153560 (msg 1: 0x14F1B0) | 0x158BB0 | 0x15F8C0 (msg 1: 0x15BAB0) | 0x1664B0 |
| Code range | 0x14F1B0-0x154AF0 | 0x154FE0-0x159100 | 0x159520-0x1607xx (lower helpers 0x159520-0x15F200) | 0x160AD0-0x166E00 |
| Props (0x6E3360 + id*4) | 0x6E50E4 | 0x6E8244 | none | none |
| Reverb room / slow-motion room (0x6E3128 + id*8) | 43 / 117 | 27 / 101 | 44 / 118 | 55 / 129 |
| SE row (0x7AD248 + id*12) | {5, 8, 8} | {5, 8, 8} | {5, 9, 9} | {5, 9, 9} |
| Light row (0x6C9BF8 + id*0x140) | 0x6CAEB8 | 0x6C9D38 | 0x6CAFF8 | 0x6CBC78 |
| Fog row (0x6C9318 + id*0x20) | 0x6C94F8 | 0x6C9338 | 0x6C9518 | 0x6C9658 |
| Flyby (0x63FC90 + id*8) | 0x63FC3C, 1 script | the same script | none | none |
| CompanionStages 0x695978 | 0x10 | 0x1A | 0xFE (a lower tier) | 0xFE |

* Notes on the table addresses:
  * The guide's "StageDrawFuncTables 0x6E2F78 + id * 0xC" is wrong: it is one pointer per
    stage (+ id * 4).
  * The prop table is 0x6E3360 + id * 4, not 0x6E3480.
* Ambience bank: g_awStageEnvBankFileIds 0x693D90 gives file 1370 for all four ids. That is
  `env_AG.wva` (datahdd 396): 25 waves, 587,236 bytes.
* Unused ids **0x22 / 0x23** ("evening" upper / lower) appear in the same switch cases as
  AG:
  * GetNextTransitionID, TransitionDefinitions and ProcessStageTransitionCamera all include
    them.
  * 0x22 has its own `UnusedStage22_UpdateAndDraw` 0x159480, which draws one object.
  * SetupFloorAndWalls has no case for 0x22 / 0x23.
  * They are not ported.
* The day and night stages use the **same ground set-up functions** and identical ground
  data (section 3). Night top has its own code (56 functions); night lower has its own
  copies of the lower helpers (0x160AD0-0x166E00).

### 1.2 Reachability in DOA2U

| Mode / list | 0x0F day upper | 0x01 night top | 0x10 / 0x1A lower |
|---|---|---|---|
| Stage Select (rows 0x6E22A4, 0x18 each, +0xD three variant ids) | row 4: variants 0x0F 0x0F 0x0F; name sprite 0x50037, preview 0x50018; singles span only (Tag rows 16-20 hold no AG) | no | no |
| Random, singles (0x692BD0, 21 stages; also CPU vs CPU / Watch via 0x8783B5) | yes | no | no |
| Random, Tag (0x692BC8 = {9, 0x37, 0x38, 0x33, 0x36}) | no | no | no |
| Story (StoryModeDefs 0x692658, 0x54 per character, stage at +6, TransitionID at +7) | via the story random pool 0x692BA4 (20 stages) | **only here**: Jann Lee (row 2) fight 6 vs Lei Fang, Lei Fang (row 10) fight 6 vs Jann Lee | no |
| Survival | no (Survival is Danger Zone) | no | no |
| Falling | | | **the only way in**: from the upper stage's garden (TransitionIDs 2, 4, 5, 6) |

* The runtime story list is StoryModeStageList 0x8A3A30, read through GetStageIDToLoad
  0xC7C80.
* At the start of a fight, FUN_000C7F00 sets TransitionID 0, or the story row's +7.

Areas:

* Every fight starts in upper area 0 (the ring).
* Upper area 1 (the garden) is reached by falling off the ring (TransitionID 1).
* Lower area 0 (the balcony) is reached only by falling from the upper stage with z > 2.3
  (TransitionID 2; 3 also maps there).
* Lower area 1 (the basin) is reached by the other falls from the upper stage (4, 5, 6) or
  by falling off the balcony (TransitionID 10).

### 1.3 Does DOA3 have a stage at this location?

No. DOA3's STAGE_ID enum holds:

* 0x34 Lorelei; 0x35 / 0x3C DOATEC HK; 0x36 / 0x40 Lost World; 0x37 Ice Cave.
* 0x38 / 0x47 Beach; 0x3A Forest; 0x3B Iron Hell; 0x3D Danger Zone; 0x3E Pancratium.
* 0x3F / 0x43 Azuchi; 0x41 X-Octagon; 0x42 the Lorelei cutscene; 0x44 Snow; 0x46 Tao;
  0x48 Aqua Palace.

None of them is Aerial Gardens. The only traces in Default.xbe are:

* Unreferenced debug strings at 0x22CDF0 / 0x22CE14 / 0x22CEBC / 0x22CF68 / 0x22CF88 /
  0x22D0C8 ("THE AERIAL GARDEN (DAY / NIGHT / EVENING UPPER / LOWER)").
* Localized names in the table at 0x30CBD0 + id * 0x14:
  * ids 0x0F / 0x22 read "- THE AERIAL GARDEN -" (0x30CCFC / 0x30CE78);
  * ids 0x10 / 0x1A / 0x23 read "- THE WATER FALL -".
* The dead AG pairs in DOA3's tier-partner table g_abStageTierPartner 0x2FF818, which keeps
  DOA2U's layout.

**The port is fully distinct.** Nothing in DOA3 can be reused as the stage itself. DOA3's
**tier machinery** is the same as DOA2U's, though, and is reused (section 5).

## 2. Stage Select, lights, flyby

* **Select row.**
  * Add one singles row, "Aerial Gardens", for day upper.
  * DOA2U's row offers the same id three times. A DOA3 variant for night top needs the
    16-byte variant-array fix (STAGE_SELECTION_AND_REPLAY.md 1.2). Until then, night top is
    reachable only by a debug switch.
  * The lower ids are never selectable.
  * Leave AG out of Tag, as DOA2U does.
* **Random / Story / Time Attack.**
  * Add day upper to the singles random pool and to DOA3's Story / Time Attack pool 0x303488
    (through `d2s_pool_build`).
  * DOA2U puts night top only in two scripted story fights. DOA3's Story has no equivalent,
    so night top stays Select-only (as a variant).
* **Flyby.** The upper stage has 1 script at 0x63FC3C, shared by day and night. The lower
  stage has none (in DOA2U the intro never plays there).
* **Lights / fog.** Use the rows in 1.1. The upper code also overwrites ActiveLightDescs
  each frame from 0x6E7920 (day). This is part of E9 below.

## 3. Ground (SetupFloorAndWalls 0x143B10)

### 3.1 Areas

All heights are `(cell & 0xFFF) / HeightScaleFactor + ReferenceY + 1.0`. Floor values are
`cell >> 12`.

| Stage / SubStageID | DOA2U set-up (renamed) | Dat section / sub | Grid, cell, ref y | Walkable floors (y) | Walls |
|---|---|---|---|---|---|
| Upper 0: the ring | CreateGround_AerialGardensUpperRing 0x140BD0 | 0 / 0 | 187x175, 0.25, -0.021; x -46.75..-0.25, z -19.25..24.25 | 0: 1001 cells, 8: 286 cells; the ring at y 1.93-1.94, x -31..-18.25, z -5..7; 15 outside | 122: 0x12 x48 and 0x14 x42 (0.98-3.66 tall, round the ring), 0x17 x1 (1.89), 0x1F x2 (3.65), 0xFE x29 |
| Upper 0, OtherData | same function (sub 3) | 0 / 3 | 85x81, 0.25, 4.94; x -35..-14, z -9..11 | 10 (1248) / 13 (1756) at y 5.94 over the ring; 15 | 20, all 0xD at height 0 |
| Upper 1: the garden | CreateGround_AerialGardensUpperGarden 0x140850 | 1 / 0 | 222x221, 0.25, -0.411; x -33.25..22, z -39.75..15.25 | 0 (2261, y 0.86-1.39), **6 pond** (3663, y 0.70-1.27, x -12.5..8.5, z -22.5..-1.75), 8 (1439), 9 (183, x -14.5..-12.25, z -17..-10.5); 15 | 251: 0x10 x18, 0x12 x6 (5-6 tall), 0x16 x14 (pass-through, 0-1.3), 0x17 x151 (0.38-5.32), 0x1A x3, 0xFE x59 |
| Lower 0: the balcony | CreateGround_AerialGardensLowerBalcony 0x140AF0 | 0 | 311x310, 0.1, 6.693; x -18.2..12.8, z -9.8..21.1 | 0 (1406) and 8 (5758) at y 7.73-7.88, x -7.4..1.8, z 1.7..11.5; 15 | 110: 0x12 x11, 0x14 x12 (balcony edge z 1.7, 0.54-1.23 tall), 0x17 x49, 0x22 x6 (z 1.7, 1.2-1.7), 0xFE x32 |
| Lower 1: the basin | CreateGround_AerialGardensLowerBasin 0x140930 | 1 | 178x156, 0.25, -0.338; x -23..21.25, z -20..18.75 | 0 (388), **6 water** (1247, y 1.04-1.40), 8 (310), 9 (55, x -7..-4.5, z -7.75..-4); 15 | 204: 0x10 x45, 0x12 x41, 0x14 x8, 0x16 x5, 0x17 x31, 0x1A x27, 0xFE x47 |
| Lower 2: stones only | CreateGround_AerialGardensLowerStoneGround 0x140A10 | 2 | 65x70, 0.25, 4.09, **HeightScaleFactor 256**; x -8.25..7.75, z 0..17.25 | 0 / 8 / 15; the balcony at y 7.7 | the same 110 walls (in x / z) as lower 0 |

Notes:

* **Lower SubStageID 2 is never a fighter area.** SetupSubStage 0x144660 never sets it.
  The only writer is ProcessAerialGardensLowerFallingStones 0x15F200, through FUN_00144850
  (save, set SubStageID 2, SetupFloorAndWalls) and FUN_00144890 (restore). It swaps the
  ground in for one frame so that 10 falling stones can bounce on it (E21). **So D2S_AREAS
  stays 2.** Do not make section 2 a converter area. The stone effect samples its own host
  copy of section 2, and that sampler must honour scale 256. The converter's
  `replay_ground` ignores HeightScaleFactor, and `ground_y` divides by 1024. Neither matters
  as long as section 2 is not converted.
* **OtherData** (upper area 0, sub 3) is a second grid sitting 4 units above the ring:
  floors 10 / 13 with 0xD edges.
  * It is the guide's "raised ground" (8.3).
  * It is read only through GetCellTypeAt 0x146A60 with `otherData = 1`. The callers are
    ConstrainCameraToStage (0x394E7), SetMirrorMode, ApplyBaseFrameFromMode, 0x45760 and
    0x10F680.
  * SampleHeight reads it only when it is passed explicitly.
  * DAT_00E0D64C is set for area 0. SampleHeight then returns `ref + 10000` on value-0xE
    cells; there are none here.
  * As Biolab (BIOLAB_PORT.md 3): convert it as an extra LNK section and do not hand it to
    DOA3. This is the same open question as Biolab's and Yozakura's.
* **Floor mapping by behaviour (guide 8.3):**

  | DOA2U value | Behaviour in DOA2U | DOA3 value |
  |---|---|---|
  | 0 | ground | 0 |
  | 8 | paving; footsteps tell it apart | 0 (8 would splat fighters in the open in DOA3) |
  | 6 | water: slips, splashes, water-height group 0x14C0B0 | 6 |
  | 9 | slips | 6 |
  | 15 | outside | DOA3 outside (bit 3) |

  * Footsteps keep the DOA2U value via `s_floor2u`:
    * `StageSurfaceSE_AerialGardensUpper` 0x152D70: area 0: 8 -> surface 0, else 1;
      area 1: 6 -> 6, 8 -> 0, else 5.
    * `StageSurfaceSE_AerialGardensLower` 0x15F550: area 0: 8 -> 0, else 5;
      areas 1 / 2: 6 -> 6, 8 -> 0, else 5.
    * Both are reached through GetStageSurfaceType 0x14A4C0 and FUN_0014B400.
  * Floor 6 is also one of HandleStageFallThrowMoves' "fall edge" values. On AG it never
    triggers: CheckStageFallThrow 0x10BEC0 needs wall type 0x21 (AG has none) and a row in
    0x69EED8 (AG has none). No special handling is needed.
* **Wall mapping (guide 8.4):**
  * 0x14 (upper ring, lower balcony / basin) are DOA2U's fall-over walls. On the ring and
    the balcony they lead to a fall, so map them to RAIL: DOA3 **0x18** (over-the-wall), as Koku
    An's walkway, and 0xD where they are under 1.2 (nearly all of them; 2026-12-24).
  * 0x22 (balcony edge) is the stage-specific wall-splat event type (FUN_0014A380 has AG
    cases). Map it as 0x14 and let the stage module see the event.
  * 0x16 is pass-through: DOA3 0xE, as Koku An.
  * 0x17 walls are height-checked: cut them at LOW_WALL_TOP (`ground_out`).
  * 0x10 / 0x12 / 0x1A / 0x1F / 0xFE use the guide table.
* **The converter today:** `D2S_AREAS = 2` and `D2S_COUNT = 2` (doa2u_stage.h). AG needs
  4 more k_stage entries (or 2, if day and night share ground and only the xpr / code
  differ). Each has 2 AreaDefs.
* **Dat size:** the lower dats are 411 KB, above 0x48000. This is no longer a problem:
  since rollback.485 each slot has 0x140000 with a 1 MB dat region (RAYHOUSE_PORT.md 1).

### 3.2 LNK sections to emit

| Stage | LNK area sections | Extra sections kept as-is |
|---|---|---|
| Upper | area 0 = dat 0/0, area 1 = dat 1/0 | OtherData (0/3); dat sections 2-4 (stage data the code reads: check every `+section` read of 0x1528D0 / 0x153C40 / 0x14E170 before dropping any) |
| Lower | area 0 = dat 0, area 1 = dat 1 | dat 2 (the stone ground, scale 256) and sections 3-9 (curves / object tables: check the readers in 0x159630 / 0x159F00 / 0x15A8E0 / 0x15ACD0) |

## 4. Effect inventory

The DOA2U functions are listed by what they do. "Area" is the SubStageID gate. Every row
needs fight + replay handling (section 7) unless it is marked cosmetic. The shared engine
pieces are the same as on the other ports:

* the scenery / fade / instance-list helpers 0x14C770-0x14F0E0 (0x14CA60, 0x14CB30, 0x14E950,
  0x14EB50, 0x14ECF0, 0x14DD70, 0x14DF50, 0x14D830, 0x14D040, 0x14D4E0, 0x14CF00);
* morph blocks 0x5DAA0 / 0x5DB80;
* wind 0x26BB80 / 0x26BD20;
* stage SE: TriggerStageSERecord 0x26A730, GetStageSERecord 0x26A7E0, StopStageSE 0x26A7B0,
  0x26A6E0, 0x26A770;
* SetExtraEffectFunc 0x286B40 and StartRumbleNoSource 0x292BC0;
* DrawEffectObject 0x287C20 / 0x287DD0, the UV helper 0x286620,
  StageFx_DrawStretchedBetweenPoints 0x230BE0, the bolt 0x2DBE0 / 0x2DC70;
* **the water / splash module 0x27C400-0x2801E0**. DOA3 kept the same code at
  0xE4BB0-0xE8290 (see BURAIZENIN_PORT.md and ISLAND_PORT.md).

### 4.1 Upper stage (day 0x154C10 / Init 0x154AF0; night 0x159100 / 0x158A90)

| # | Effect | DOA2U (day; night equivalent) | Area | Port |
|---|---|---|---|---|
| E1 | Frame set-up: 0x14C770, time step 0x286B50(1.045); on the reset flag (+0x87) water reset 0x27C9C0 / 0x27D490 (night also 0x27CEF0 / 0x27D260) and 0x14CB30 (night 0x155280) | 0x154C10 head; 0x159100 head | all | aerialgardens.c frame head |
| E2 | Stage-state network sync | 0x156920 (night 0x155040) | all | not ported (online off); keep the replay half |
| E3 | Area-dependent scenery draws: 0x14F5B0 (bone-projected decals, IsCameraCut), 0x150F70, 0x14F970 (camera / occlusion fades of objects near walls, FindNearestWallForFighter, alphas 0x6E4ED4 x26), 0x150B90, 0x150D30, 0x14C880 | night: 0x156C30, 0x157510, 0x157AC0, 0x157C60, 0x1550A0 | per area | d2s scenery list + host fade (Koku An's occlusion fade precedent) |
| E4 | **Railing break** (25 pieces, g_abAerialGardensUpperRailing 0x6E5130, 0x24 stride; reset by 0x14CA60 at the intro). HandleAerialGardensUpperRailingBreak 0x1536D0: in area 0, a fighter whose WallSplatState is 4 (falling over) breaks the nearest piece. CreateAerialGardensUpperRailingDebris 0x150130 then throws 31 pieces (offsets 0x6E54B8, state 0xE0E218 / 0xE0E220; gravity 0.00272; they bounce on the ground at x >= -22.5, else at y -10; life -0.05 per step), with SE record 0x74 at the piece and rumble 0x2B6 on both pads. The pieces are drawn by 0x14FE30 (synced by 0x1503A0) | night: 0x1570F0 / 0x157260 (state sync), same tables shape | 0 | aerialgardens.c; trigger from DOA3's over-the-wall fall on the ring's 0x18 walls (StartWallSplatReactions 0xA7990 state), not from DOA2U's WallSplatState; replay +0x45 equivalent |
| E5 | Railing state sync + replay: 0x153A70 (net byte 1, ReplayData +0x45: 7-bit index + flag) | night 0x1570F0 | 0 | replay ring (section 7) |
| E6 | Hit-reactive hanging objects: 0x150660 tests both fighters' bones (7 per fighter) against 2 objects (0x6E5BA4 / 0x6E5C14), swings them (0x1504B0, table 0x6E5C40) and plays SE 0x73. The hit direction is stored in ReplayData +0x44 and the net buffer. The 2 prop colliders (E15) are probably the same 2 objects: check | area-gated in 0x154C10; night uses its own copy | 1 | aerialgardens.c; bones from DOA3's bone array |
| E7 | Scenery objects: 0x151570 (objects 99, 0x67, 0x68, 0x69); object 0x55 faded by 0x6E4FC4; 0x14CF00 (0x90, 0x91); 0x1514D0; 0x14DF50 / 0x151EB0; 9 opaque objects from 0x6E4780; 0x14D040(1, 0); 0x14D4E0 | night: objects 0x68, 0x6C, 0x6D, 0x6E; object 0x5A faded by 0x6E8124; 0x158660; 0x155190; 0x14D040(4, 0); 0x155860 | all | d2s draw lists |
| E8 | **Water** (the pond, floor 6): 0x27D840(0/1), 0x27CB40, 0x27FBC0, 0x27DEF0, 0x27F200 (splash flags -> SE), 0x27CC10, plus 0x154950, 0x153130, 0x14ED90; init 0x27D7E0(0/1), 0x27FCD0, 0x27EE10, DAT_00E0E020 = 0x1567E0. Bone splashes: 0x154560 -> 0x27DB10 | night: the same shared calls | **1 only, and not when StageAnimFrozen** | DOA3's water module 0xE4BB0-0xE8290 (as Burai Zenin / Island); shared-core work |
| E9 | Lights: unless both fighters are Tengu, copy 0x6E7920 into ActiveLightDescs; 0x152640 | night: own table | all | d2s lights hook (the Tengu test is DOA2U-only; drop it or map it to DOA3's boss) |
| E10 | Morph-block animation (water surface / foliage): 0x152070, 0x152410; Init 0x153D80 | night: equivalents in 0x154FE0-0x159100 | all | d2s morph (Yozakura precedent) |
| E11 | 0x153F20 (Damp, Random): an ambient object animation (unclassified) | | all | read before porting |
| E12 | Object 0xA5 animation: 0x152990 | | all | aerialgardens.c |
| E13 | Scenery lists: 0x151D30(0x6E7038, 0xB), 0x1518B0, 0x14D830, 0x14E3F0 | night: 0x151D30(0x6E8500, 0xB), 0x1518B0, 0x155BB0, 0x1569A0, 0x1562C0 | all | d2s scenery list |
| E14 | **Stage SE driver** 0x14F2F0: stops the ambience on reset (emitters 0x98-0x9B, record 0x76; it also stops the lower tier's 0xA9-0xB5 and 0x84-0x88, because both slots are loaded); plays SEs at the fighters' bones; replay-aware | night: 0x1569A0 area | all | d2s SE interpreter (after the bank fix) |
| E15 | Props: StageProps_Count2 0x19AA00, AerialGardensDayUpper_GetPropCollider 0x14FDB0 (table 0x6E50F4, stride 0x1C, 2 props, SampleHeight) | night: collider 0x157070, table 0x6E8254 | all | D2SProps |
| E16 | Extra effects: slot 1 = 0x153590, slot 3 = 0x14F280 (light set-up and the water's lighting) | night: slot 1 = 0x158FC0, slot 3 = 0x1568B0 | all | d2s extra-effect slots |
| E17 | Init: world +1 y into 0xE0DB00; scenery 0x14E950(slot, 0x9F, 0x14C750), 0x14EB50(slot, 0xA0), 0x14ECF0(slot, 0x6E7FFC, 0x6E8000); railing reset 0x14CA60(0x6E57E0, 0x6E57A0); 0x151730, 0x14CB30, 0x14CEB0, 0x14D0E0, 0x14D470, 0x14C810; 26 alphas at 0x6E4ED4 set to 1; 0x153C40, 0x14E170, 0x153D80, 0x1528D0, 0x14DD70 | night 0x158A90: 0x14E920(0x1567E0), 0x14E950(slot, 0xA5, 0x155020), 0x14EB50(0xA6), 0x14ECF0(0x6E9074, 0x6E9078), 0x14CA60(0x6E82CC, 0x6E828C), 0x155280, 0x155600, 0x1557F0, 0x158700, 0x155E30, 0x155F90 | | aerialgardens.c init |
| E18 | Night only: 0x158BE0, 0x158400, 0x158890: lamp / glow objects 0x24 / 0xA2, blended, hidden in cutscenes | night | all | aerialgardens.c (night) |

### 4.2 Lower stage (day 0x160750 / Init 0x1605A0; night 0x166E00 / 0x166C50, own copies)

| # | Effect | DOA2U (day) | Area | Port |
|---|---|---|---|---|
| E19 | Frame set-up: 0x15BB60 (net / replay of TransitionID, the arrival flags 0xE13EE0-0xE13EE2), 0x286B50(1.31); reset: water 0x27C9C0 / 0x27CEF0 / 0x27D260, 32 instance flags, 0x15DAC0; 0x15BCE0; on 0xE13EE2: 0x15A8E0, 0x15ACD0, 0x15AFF0, 0x15DAC0, 0x153BD0(0x6E9600, 6) | | all | aerialgardens.c |
| E20 | Area-ordered scenery draws: 0x15BD70 (camera / occlusion fades, as E3), 0x15FB80, 0x160240 / 0x15DB20 / 0x15B5B0 (order swapped by area), 0x15DE40, 0x15AB10, 0x15C1A0 (bone decals), opaque lists 0x6E909C (4), 0x6E90A8 (2), 0x6E90AC (4), 0x15FAC0, 0x15D1E0, 0x15EE70, 0x15A9C0, 0x159BF0, 0x15A1E0 | | per area | d2s draw lists |
| E21 | **Falling stones**: ProcessAerialGardensLowerFallingStones 0x15F200. In area 0 only, 10 stones (0xE139F8, 0x54 stride) fall and bounce on the **area-2 ground** (section 3.1); SE 0x7F-0x81 at random. A new burst comes from 0x15F020 at random: 1 in 1800 frames, or 1 in 60 when 0x350E0(camera) is nonzero. Drawn by 0x15B9E0 | | 0 | aerialgardens.c; host copy of dat section 2 (scale 256); cosmetic, but its Random calls must stay in step (replay) |
| E22 | **Balcony break**: HandleAerialGardensLowerBalconyBreak 0x15FCE0. In area 0, a fighter whose WallSplatState is 4 breaks the nearest of 4 pieces (g_abAerialGardensLowerBalcony 0x6E9CA8, 0x2C stride). 0x15D580 throws the pieces (SE 0x7C, rumble 0x2B6), and they splash when they reach water (0x27CFF0, surface test 0x102410). Net / replay: 0x160100 | | 0 | aerialgardens.c; trigger from DOA3's over-the-wall fall on the balcony's 0x18 walls |
| E23 | **Basin railing**: ProcessAerialGardensLowerRailing 0x15E010. In area 1 there are 14 segments (g_abAerialGardensLowerRailing 0x6EAEB0, 0x30 stride). A wall hit (WallSplatState 1) sways the nearest segments and plays SE 0x7E. A fall-over (state 4) breaks the nearest of the first 7 (flag +0x1E); 0x15B230 animates the break, with SE 0x7D and rumble 0x2B6. ReplayData +0x46, net byte 3. Drawn by 0x15B4F0 / 0x15E960 | | 1 | aerialgardens.c; trigger from DOA3's wall-hit / over-the-wall state |
| E24 | **Arrival debris**: CreateAerialGardensLowerArrivalDebris 0x15A580 (Init). When StageTransitionPhase is set and TransitionID is 2-4, 17 pieces start round the higher fighter (0xE135A0, 0x40 stride). They are moved by 0x15CFD0 and drawn by 0x15A7C0; object 0xA0 is drawn by 0x15A4F0 | | arrival | aerialgardens.c, run from the tier-switch hook |
| E25 | **Arrival SEs**: ProcessAerialGardensLowerTransitionSE 0x15C610. On reset it stops emitters 0xA9-0xB5 and records 0x84-0x88. At a transition it plays 0x85 (faller) / 0x86 (jumper) for TransitionIDs 2 / 3 / 7, and 0x87 / 0x88 for 4 / 5 / 6 / 8 / 9, at the bone positions. It records ReplayData +0x5A / +0x5B / +0x5C | | arrival | d2s_se_trigger from the tier-switch hook |
| E26 | Move-triggered petals / leaves: 0x160240 (move-id tables 0x6EA9B0 / 0x6EA9C4 / 0x6EA9CC, a Jann Lee special case, SE 0x82, SampleHeight) with particles 0x15DCF0 / 0x15DE40 | | all | aerialgardens.c; needs DOA2U -> DOA3 move-id mapping (or drop the move test) |
| E27 | Wind-driven ambience: 0x15E6F0 (wind 0x26BB80, GlobalTimeScale) | | all | aerialgardens.c |
| E28 | Morph animation: 0x159F00 (init), 0x159FF0 | | all | d2s morph |
| E29 | **Water** (the basin, floor 6): 0x27D840(0/1), 0x27CB40, 0x154950, 0x153130, 0x14ED90, 0x27FBC0, 0x27DEF0; 0x27F200 -> SE record 0x83 at the splashing fighter; 0x27CC10; init 0x27D7E0(0/1), 0x27FCD0, 0x27EE10 | | all (when not frozen) | DOA3 water module |
| E30 | Lights: 0x153BD0(0x6E9600, 6), 0x151D30(0x6E9600, 6), 0x1518B0, 0x15A1E0; camera flag 0xE141C4 for camera states 6 / 0x1B | | all | d2s lights |
| E31 | Extra effects: slot 0 = 0x15F8F0, slot 1 = 0x15F950 (cutscene-aware), slot 3 = 0x159520, slot 5 = 0x159590 | | all | d2s extra-effect slots |
| E32 | Init 0x1605A0: 0x1595E0 (world +1, stores TransitionID in 0xE13EE0), water init, 0x14E920(0x162DE0), scenery 0x14E950(slot, 0xBD, 0x159500), 0x14EB50(0xBE), 0x14ECF0(0x6EB368, 0x6EB36C); 22 alphas at 0x6E90BC; 0x159630, 0x159BA0, 0x15FA20, 0x159800, 0x159F00, 0x15A450, 0x15A8E0; balcony reset 0x6EAED4 x14; arrival debris (E24); 0x15B970 | | | aerialgardens.c init |

Night lower (0x160AD0-0x166E00) repeats this list with its own copies. For example,
0x160B80 is the counterpart of 0x1595E0, 0x160D30 of 0x159800, and 0x160C80 of 0x159750.
It differs in one way: **GetStageTransitionAnchor 0x14B010 has no case for 0x1A**
(section 5.4).

## 5. Transitions, falls and danger zones

### 5.1 DOA2U's rules

**TransitionID selection** (GetNextTransitionID 0x1441B0; 0x144840 is a thunk to it):

* **Upper (0x0F / 0x01 / 0x22):**
  * If x <= -22.5 or z <= -5.55, the fighter goes down to the lower stage:
    * z > 2.3: TransitionID **2**;
    * z <= -6.5: **6** if x >= -19, else **5**;
    * otherwise **4**.
  * Otherwise TransitionID **1** (the ring to the garden, on the same stage).
* **Lower (0x10 / 0x1A / 0x23):**
  * SubStageID 0: TransitionID **10** (the balcony to the basin).
  * Otherwise: **7** if z > 0.7x + 1.1275; else **8**, or **9** when the current
    TransitionID is 8.

**Area selection** (SetupSubStage 0x144660):

* Upper: TransitionID 1 -> area 1; anything else -> area 0.
* Lower: TransitionIDs 4, 5, 6, 8, 9, 10 -> area 1 (the basin); 2, 3, 7 -> area 0 (the
  balcony).

**TransitionDefinitions 0x6A7E98** (12-byte rows {stage, type, ExtraInfo*, drop offset}):

* 0x0F / 0x01 / 0x22: type 0 (upper of a pair), ExtraInfo 0x6A7B40, offset 0.5.
* 0x10 / 0x1A / 0x23: type 1 (lower), the same ExtraInfo, offset -1.0.

**TransitionExtraInfo 0x6A7B40** (20 bytes {PlayerPosition, u16 Rotation, LoadsOtherStage,
type, flag 0x10}), indexed by TransitionID. The flag at 0x10 is 0 in every row. Rotation
5461 = 30 degrees.

| TransitionID | PlayerPosition | Rotation | LoadsOtherStage | Lands in |
|---|---|---|---|---|
| 0 | (-25.95, -20, -2.9) | 0 | 1 | (fight start) |
| 1 | 0 | 0 | 0 | upper area 1 |
| 2 | (-25.95, -20, -2.9) | 0 | 1 | lower area 0 |
| 3 | (-28.63, -20, -4.8) | 5461 | 1 | lower area 0 (not produced by GetNextTransitionID) |
| 4 | (-27.63, -20, -4.8) | 5461 | 1 | lower area 1 |
| 5 | (-27.5, -20, -10) | 0 | 1 | lower area 1 |
| 6 | (-25.5, -20, -10) | 5461 | 1 | lower area 1 |
| 7 | (-19, -20, -10.5) | 0 | 0 | lower area 0 |
| 8 | (-17.25, -20, -9.5) | 0 | 0 | lower area 1 |
| 9 | (-17.25, -20, -9.5) | 0 | 0 | lower area 1 |
| 10 | 0 | 0 | 0 | lower area 1 |

**The switch** happens in FUN_00102DC0 (from DetectStageFall 0x107FD0, called by
UpdateWallAndFallingInteractions 0x108200):

1. FUN_00145010 computes the TransitionID from the faller's x / z and calls SetupSubStage.
2. GetTransitionData reads the row.
3. If LoadsOtherStage is set, it waits for the companion slot (WaitUntilCompanionStagesLoaded)
   and does CurrentStageSlot ^= 1.
4. It re-bases both fighters, PhysicsData, TempPos, the air velocities, the stored ground
   heights, the air targets and the camera:
   * type 0 (upper): p' = rotate(p - PlayerPosition, -Rotation);
   * type 1 (lower): the inverse, p' = rotate(p, +Rotation) + PlayerPosition.
5. Then InitStageCollisionData runs.

So **each of the falls 2-6 places the same lower ground at a different offset and rotation
from the upper stage**.

**TransitionIDs 7-9 (answered 2026-12-20).** They come from the basin's pits (the fall
edges funnel a fall into the south-west one). Their rows are type 0 with PlayerPosition
(-19 / -17.25, -20, -10.5 / -9.5) and LoadsOtherStage 0: the re-base **lifts** both
fighters 20 units inside the lower stage, and the stage-fall setup then puts the faller on
the waterfall top and drops it into the basin. That is the design, not a bug.

**The fall's start and landing (DOA2U's stage-fall setup 0xF55A0, once per fall after the
switch; Ghidra plates written).**

* It asks the stage's FUN_0014AF60 for a mode, a waypoint and a target. For the lower
  stages (day and night) that is 0x15F5E0, by TransitionID:

  | TID | Waypoint (start) | Target (landing) |
  |---|---|---|
  | 2, 3 | 0x6EB390 (-2.75, 21, 7) | (-4.5, 8, 4) (the balcony) |
  | 4 | 0x6EB370 (-2.006, 22, 3.5) | (-2.006, 1.462, -1.559) |
  | 5, 6 | (8, 20.475, 2.75) | (4, 1.462, 0) |
  | 7 | 0x6EB380 (3.75, 21, 7) | (-4.5, 8, 4) |
  | 8, 9 | the nearer of (10.795, 21.35, -0.833) and (9.3, 21.35, 2) | (0, 1.2, -2.125) |
  | 10, upper 1 | none: the common prediction | |

  With a stage-fall throw (FUN_001020D0, table 0x6A8210) 5-9 give a target only.
* Mode bit 0 puts the faller at the waypoint (NoMove). Bit 1 aims it at the target: the
  frames to the target's height t (FUN_000F3820), the air velocity (target - position) / t,
  the facing along it (turned round unless back-facing).
* A stage-fall throw (AnotherMoveRequirementThing kind 5) gets no velocity; DOA2U moves
  the pair to the target instead.
* The jumper: StartStageTransitionJump 0x102AC0 passes **the jumper** to
  GetStageTransitionAnchor; 0x15EF80 picks the anchor nearest to it. Night lower uses the
  same function through the 0x102AC0 fallback FUN_00101AF0 (stages 0x10 / 0x1A / 0x23).
* TransitionID 3 is never produced by the upper rule.

**Other rules:**

* **Fall over a wall.** IsStageFallOverWallAllowed 0x101B80 allows the AG ids always
  (WallSplatState 4, FALLING).
* **Not a stair transition.** IsStairTransition 0x101D60 has no AG case.
* **No other fall rules.** AG is not in CheckSecondaryFallOverStage 0x101C00, 0x101B10,
  0x101C70 or the start-position table.
* **Stage-fall throws.** HandleStageFallThrowMoves 0x10EBE0 / CheckStageFallThrow 0x10BEC0
  have no AG trigger (3.1).
* **Wall-splat events.** FUN_0014A380 (the stage wall-splat event switch) has cases for
  night top and day upper.
* **Damage.** No AG-specific damage code was found. A fall's damage is the hit's and the
  landing's, as on DOA2U's other tier stages (confirm at runtime).
* **Round state.** The round reset FUN_000CE5B0 resets the tier only for stair transitions.
  **Later rounds stay where the last fall ended** (the lower stage, or upper area 1). A new
  match goes through FUN_000C7F00 (TransitionID 0, or the story row's).
* **Day / night pairing.** CompanionStages 0x695978: [0x0F] = 0x10, [0x01] = 0x1A,
  [0x22] = 0x23. Day falls to day and night to night, never mixed.

### 5.2 Camera and fade

* At the switch, SelectCameraStateForBattlePhase 0x3C8D0 asks for state **0x1B**
  (ProcessScriptedStageCamera 0x32A90). That picks one of the first group of matching shots
  in 0x64A560 (rows of 0x3C bytes: {script, keyframes, stage, ..., TransitionID at +0xC}).
* AG's rows, one keyframe each:

  | Row | Stage | TransitionID | Script |
  |---|---|---|---|
  | 0x64AE0C | 0x0F | 1 | 0x649018 |
  | 0x64AF74 | 0x01 | 1 | 0x649018 |
  | 0x64AE48 / 0x64AE84 / 0x64AEC0 / 0x64AEFC / 0x64AF38 | 0x10 | 3 / 5 / 6 / 8 / 9 | 0x649190 / 0x6492B0 / 0x6493D0 / 0x6494F0 / 0x649610 |
  | 0x64AFB0 / 0x64AFEC / 0x64B028 / 0x64B064 / 0x64B0A0 | 0x1A | 3 / 5 / 6 / 8 / 9 | the same scripts |
  | 0x64A68C / 0x64A6C8 / 0x64A8E4 / 0x64A920 | 0x10 | 7 / 9 | 0x64A140 / 0x64A260 |
  | 0x64A704 / 0x64A740 / 0x64A95C / 0x64A998 | 0x1A | 7 / 9 | 0x64A140 / 0x64A260 |

  The last two rows of the table are in earlier groups of the shot table.
* ProcessStageTransitionCamera 0x33780 sets wStageTransMode **5** on the lower ids, or
  **12** when its flag is set (always on the lower stage, and in a day-lower cutscene).
* There is no fade: the switch is a cut to the shot.
* DOA3 side: Koku An's `nk_fall_camera` (KOKUAN_PORT.md, "The fall's camera") reads DOA2U's
  shots from DOA2.xbe and drives DOA3 state 6 (0x21DD0). Generalise it with a per-stage
  shot list.

### 5.3 Danger-zone data in QueryStageBoundaryAndDangerWalls 0x105380 (shared; not renamed)

* **Fall edges** (branch 3: FALLING and no transition running; returns type 0x19 and
  reflects at half speed):
  * Upper, SubStageID 1: set 0x440D10 (points 0x440CE0: (-18, -14.5), (-16, -14.75),
    (-14.762, -15.672)).
  * Upper, if that misses and FUN_0014E3C0 is true (SubStageID 1 and the fall's start z
    0xDF3C00 < -10.35): set 0x440D18 (points 0x440CF8: (-13.834, -9.818), (-16, -10.75),
    (-18.5, -10)).
  * Lower, SubStageID 1: 2 sets at 0x440D58 (0x440D20: (-7.138, -4.56), (-9, -6.5),
    (-10, -6), (-9.623, -4.536); 0x440D40: (-4.7, -11), (-3.5, -9.72), (-3.257, -9.7)).
* **Move-dependent boundaries** (type 0x11):
  * Upper, SubStageID 1: 1 set at 0x440758 (0x440738: (-16.25, 2.5), (-14, -0.875),
    (-16.4, -5.45), (-20.85, -9)).
  * Lower, SubStageID 0: 1 set at 0x4407D8 (0x4407C0: (-6.2, 11.4), (-6.2, 5.4),
    (-7.1, 5.4)).
  * Lower, SubStageID 1, only when the match counter is >= 2: 2 sets at 0x4407B0 (0x440760
    and 0x440788, 5 points each).

### 5.4 Mapping onto DOA3 (feed DOA3's mechanism, do not reimplement)

| DOA2U | DOA3 equivalent | Plan |
|---|---|---|
| Tier pair: CompanionStages 0x695978 | g_abStageTierPartner 0x2FF818 (same layout; already holds the dead AG pairs at 0x01 / 0x0F), AssignStageToSlots 0x7CBA0, WaitForTierPartnerLoad 0x7D4F0, slot records 0x5B20F6 | **relocate the partner table** (selection doc 6.2) and add 2 pairs: new upper day -> new lower day, new upper night -> new lower night |
| TransitionDefinitions 0x6A7E98 | DOA3 0x21FC58: the **same 12-byte layout**, 9 DOA3 rows + 0xFF; readers GetTransitionData-equivalent 0xA8370 (0xA8388, 0xA83A5, 0xA83B8) and FindStageTransitionDefinition 0xA8420 (0xA8433) | relocate to a host block: DOA3's rows + 4 AG rows (upper: type 0, offset 0.5; lower: type 1, offset -1.0) |
| TransitionExtraInfo 0x6A7B40 | the same 20-byte layout (DOA3's rows 0x21FAEC / 0x21FB28 / 0x21FB68 / 0x21FC44 / 0x21FA10) | copy DOA2U's 11 rows into a guest block and point the AG rows at it. DOA3 rows all have PlayerPosition 0, so **the offset / rotation path of 0xA8510 is unused in DOA3 so far**. The code is there (see the next row), but test it |
| The switch and re-base 0x102DC0 | **ApplyStageTierSwitch 0xA8510**: the same code (StageBankIndex ^= 1 on LoadsOtherStage; type 0 subtract-and-rotate, else the inverse; fighters, physics 0x5CE740 / 0x5CE860, ground heights 0x5CE7F0, air target 0x9B26C4, camera) | hook it per AG id, as Koku An's `nk_tier_switch`: compute the TransitionID with DOA2U's GetNextTransitionID rule (5.1), then d2s_set_area(SetupSubStage rule), then run DOA3's body for the re-base |
| DetectStageFall 0x107FD0 | DetectStageFall 0xA77B0 (nine probes, Player +0x51 = 0xF) | DOA3's own; the converted outside cells must read as 0xF (Koku An did this) |
| Fall over a wall (0x14 walls, WallSplatState 4); IsStageFallOverWallAllowed 0x101B80 | StartWallSplatReactions 0xA7990, IsFullWallSplatType 0xAB240, approvals 0xABAE0 / 0xABB40 (Koku An extended them for its id) | map 0x14 -> 0x18 on the ring / balcony / basin edges; add the AG ids to 0xABAE0 / 0xABB40 and the Lorelei branch of 0xA7990, as Koku An |
| Fall edges (0x19 + reflection) | none in DOA3 | Koku An's `fall_edges` (d2s), generalised to a per-stage, per-area list of point sets (5.3) |
| Move-dependent boundaries (0x11) | DOA3's 0xAA8C0 via d2s `move_bounds_src` / `d2s_move_bounds` (rollback.484) | add cases for the AG ids and areas; keep the match >= 2 gate on lower area 1 |
| The fall's start and landing: 0xF55A0 with FUN_0014AF60 -> 0x15F5E0 | PredictStageFallLanding 0xA1F00, whose own stage cases (Lorelei, DOATEC HK) do the same: position, velocity over 0xA3120's time, facing | **done 2026-12-20**: `d2s_landing` (d2s_tiers.c) after 0xA1F00 runs 0xF55A0 for any stage; `D2STiers.landing` returns DOA2U's mode, waypoint and target (`ag_landing`). Stage-fall throws stay DOA3's (0xA1F00 leaves its own to the common prediction) |
| The jumper: 0x102AC0 / GetStageTransitionAnchor 0x14B010 -> GetAerialGardensDayLowerJumpAnchor 0x15EF80 (tables 0x6EB328 when the jumper's y < 10, 0x6EB298 for 7-9, else 0x6EB1E8; nearest to the jumper) | 0xA6F80 (start, 0x9B26C4 / 0x9B2832 = the jumper), 0xA2AF0 (aims at the faller's landing 0x5CE8CC) | **done 2026-12-20**: `D2STiers.jump_anchor` = `ag_jump_anchor`, once a transition, both lower stages (night through 0x102AC0's fallback) |
| Camera state 0x1B, shots 0x64A560 | state 6, 0x21DD0 | `nk_fall_camera`, generalised (5.2) |
| Round carry-over (FUN_000CE5B0 keeps the tier) | ResetTierForRound 0x76DD0 / 0x1898D0 | DOA3 keeps the tier, as Koku An showed; its partner-table loop bound (0x76E1B) is part of the 6.2 relocation |

### 5.5 What each fall does in DOA3, end to end

1. The faller goes over a 0x18 edge (ring, garden edge, balcony), or is knocked out over
   0xF cells. DOA3's DetectStageFall starts the fall.
2. ApplyStageTierSwitch runs the AG hook:
   1. TransitionID from 5.1.
   2. Area from SetupSubStage.
   3. If LoadsOtherStage: DOA3 switches the bank to the preloaded lower stage (both xprs
      are about 6 MB; DOATEC HK already does this) and re-bases with the ExtraInfo row.
   4. d2s_set_area loads the new area's ground.
   5. The lower stage's arrival code runs: E24 debris and E25 SEs.
3. The camera plays DOA2U's shot. The other fighter jumps (anchor, DOA3 prediction).
4. The next round starts where the fight now is.

## 6. Sound

* `env_AG.wva`: **25 waves, 587,236 bytes**. Both tiers use it.
  * The converter accepts at most 16 waves and SE_BANK_MAX 0x36000 (doa2u_stage.c 716 /
    753).
  * This is the same blocker as Ray House and Danger Zone. The shared core must grow DOA3's
    stage bank buffers (0x946320 / 0x97C320) or host the bank.
  * With both tiers loaded, each slot holds its own copy.
* SE rows:
  * upper {5, 8, 8}: records **110-118** (9), emitters **140-155** (16);
  * lower {5, 9, 9}: records **119-136** (18), emitters **156-181** (26).
  * d2s.c allows SE_RECS 8 and SE_EMS 12, so both must grow.
* Records the code plays by number:

  | Record | Played by |
  |---|---|
  | 0x73 | hanging objects (E6) |
  | 0x74 | railing break (E4) |
  | 0x76 | ambience, stopped on reset (E14) |
  | 0x7C | balcony break (E22) |
  | 0x7D / 0x7E | basin railing (E23) |
  | 0x7F-0x81 | stones (E21) |
  | 0x82 | petals (E26) |
  | 0x83 | water splash (E29) |
  | 0x84-0x88 | arrival SEs (E25) |

* Emitters 0x98-0x9B and 0xA9-0xB5 are stopped on reset.
* Footsteps: 3.1.

## 7. Replays

* **DOA2U** records, per replay frame, in ReplayData:

  | Field | Contents |
  |---|---|
  | +0x44 | hanging-object hit (E6) |
  | +0x45 | upper railing break index + flag (E5) |
  | +0x46 | basin railing break (E23) |
  | +0x5A / +0x5B / +0x5C | arrival SE flags / faller / jumper (E25) |

  * The balcony break goes through 0x160100.
  * The stage-transition byte goes through FUN_00100310: bit 0 lower / companion,
    bits 1-4 TransitionID, bit 5 StageTransitionPhase, plus position deltas.
  * The fall itself replays because the fighters replay. The stage state follows the
    recorded TransitionID.
* **DOA3** records per-frame state (0x250-byte records; ReplayRecordFrame 0x99F10 /
  ReplayPlayFrame 0x99D00).
  * The stage slot (+0) is restored by ReplayApplyStageState 0x9A250, which calls
    SetupFloorAndWalls.
  * The AG module must also restore its area through the `d2s_after_floor` replay guard
    (selection doc 5.2), so that the converted area matches the recorded TransitionID.
  * Put the per-frame AG state in the d2s replay snapshot ring:
    * the area;
    * the broken flags of railing, balcony and basin railing;
    * the debris / stone generators' Random state, or record the events and replay them.
* **The replay of a fall:** DOA3 replays the slot switch from its record. The AG hook at
  0xA8510 must not recompute the TransitionID from live positions during playback. Read
  it from the snapshot (Koku An's reel gating, selection doc 4.3).

## 8. Notes for the shared core / other agents

1. **Tier pairs for imported stages:**
   * the tier-partner table relocation (selection doc 6.2);
   * the TransitionDefinitions relocation (DOA3 0x21FC58; 3 reader sites in 0xA8370 /
     0xA8420);
   * a guest copy of DOA2U ExtraInfo rows.

   Aerial Gardens is the first import that needs a **second stage slot**. Koku An's fall
   stays in one slot.
2. **ApplyStageTierSwitch with non-zero PlayerPosition / Rotation** has never run in DOA3
   (all DOA3 rows are 0). Test it first with a logged fall.
3. **SE bank:** 25 waves / 587 KB; SE_RECS >= 18, SE_EMS >= 26.
4. **Water module:** AG uses DOA2U 0x27C400-0x2801E0 in upper area 1 and in the lower stage.
   Map it to DOA3 0xE4BB0-0xE8290, as Burai Zenin / Island. The water-height group 0x14C0B0
   includes all AG ids.
5. **fall_edges:** make it data-driven per stage and area (Koku An's is hard-wired).
   **move_bounds_src:** add the AG cases, including the "match >= 2" gate.
6. **Converter:**
   * 4 k_stage entries, or 2 if day and night share one ground (the ground data is the
     same; only the files differ);
   * AreaDefs for 2 areas each;
   * OtherData kept as an extra section;
   * lower dat section 2 kept as-is (scale 256) for the stones;
   * floor 8 -> 0, 6 / 9 -> 6;
   * walls 0x14 -> 0x18, 0x16 -> 0xE.
7. **Variant array** (selection doc 1.2), for night top as a Stage Select variant.
8. **Shared DOA2U findings:** recorded here, with no renames done in Ghidra.
   * Lower SubStageID 2 is a temporary ground swap through FUN_00144850 / FUN_00144890.
     Other callers of that pair: 0x166160 (night lower), 0x1A02B0, 0x1A1020, 0x1B24D0,
     0x1B2580, 0x1F7ED0, 0x223610, 0x53680.
   * FUN_00145080 / FUN_001470E0 probe another area's ground the same way.
   * GetStageTransitionAnchor has no night-lower case.
   * Fall-camera rows are 0x3C bytes, with the TransitionID at +0xC.

## 9. Suggested build order

1. **Day upper, area 0 only:**
   * new id, files, Select row, converter area 0, lights / fog / reverb;
   * ring walls (0x14 -> 0x18, but with no fall yet: keep them solid);
   * SE bank fix.
2. **Day upper, area 1:**
   * converter area 1;
   * the ring -> garden fall (TransitionID 1, same slot, PlayerPosition 0: exactly Koku An's
     single-slot pattern through the 0xA8510 hook and d2s_set_area);
   * fall camera shot 0x64AE0C;
   * garden fall edges and move boundaries.
3. **Upper effects:** water (E8, shared core), railing break (E4 / E5), hanging objects and
   props (E6 / E15), scenery, morph, lights, SE driver.
4. **Day lower as a second id and slot:**
   * partner and TransitionDefinitions relocations;
   * ExtraInfo copy;
   * the garden -> lower falls (2, 4, 5, 6) with the re-base;
   * jump anchors, camera shots;
   * converter areas 0 / 1 of sAG2_dat.bin.

   **Before this step, trace TransitionIDs 3 / 7-9 in DOA2U** (5.1).
5. **Lower internals:** balcony -> basin (TransitionID 10); fall edges / boundaries; balcony
   break, basin railing, stones (host copy of section 2), arrival debris and SEs, petals,
   water.
6. **Night variants:**
   * night top (own code 0x154FE0-0x159100; E18) and night lower (own copies; no jump
     anchor);
   * same grounds;
   * Stage Select variant.
7. **Replays** (section 7), then the Random / Story pools.

## 10. Ghidra changes (DOA2.xbe)

Renamed, with a plate comment ending "doa3-recomp: <plan>", then saved:

| Address | New name |
|---|---|
| 0x140BD0 | CreateGround_AerialGardensUpperRing |
| 0x140850 | CreateGround_AerialGardensUpperGarden |
| 0x140AF0 | CreateGround_AerialGardensLowerBalcony |
| 0x140930 | CreateGround_AerialGardensLowerBasin |
| 0x140A10 | CreateGround_AerialGardensLowerStoneGround |
| 0x1536D0 | HandleAerialGardensUpperRailingBreak |
| 0x150130 | CreateAerialGardensUpperRailingDebris |
| 0x15E010 | ProcessAerialGardensLowerRailing |
| 0x15FCE0 | HandleAerialGardensLowerBalconyBreak |
| 0x15F200 | ProcessAerialGardensLowerFallingStones |
| 0x15A580 | CreateAerialGardensLowerArrivalDebris |
| 0x15C610 | ProcessAerialGardensLowerTransitionSE |
| 0x15EF80 | GetAerialGardensDayLowerJumpAnchor |
| 0x6E5130 | g_abAerialGardensUpperRailing (byte[900]) |
| 0x6EAEB0 | g_abAerialGardensLowerRailing (byte[672]) |
| 0x6E9CA8 | g_abAerialGardensLowerBalcony (byte[176]) |

rollback.496 renamed these as well, each with a plate comment:

* the lower's frame:
  * 0x15BB60 TrackAerialGardensLowerArrivals; 0x15BD70 ProcessAerialGardensLowerOcclusionFades; 0x15C1A0 ProcessAerialGardensLowerCameraFades;
  * 0x15A8E0 ResetAerialGardensLowerBalcony; 0x15ACD0 ShiftAerialGardensLowerRailingUp; 0x15AFF0 ShiftAerialGardensLowerRailingDebris;
  * 0x15DAC0 ResetAerialGardensLowerPots; 0x160240 TestAerialGardensLowerPotBreaks; 0x15DCF0 BreakAerialGardensLowerPot; 0x15AA80 AllocAerialGardensLowerPotPiece; 0x15DE40 MoveAerialGardensLowerPotPieces; 0x15AB10 DrawAerialGardensLowerPotPieces; 0x15DB20 DrawAerialGardensLowerPots;
  * 0x160100 ProcessAerialGardensLowerBalcony; 0x15D580 CreateAerialGardensLowerBalconyDebris; 0x15D7E0 RenderAerialGardensLowerBalconyPieces; 0x15D270 DrawAerialGardensLowerBalcony;
  * 0x15FAC0 DrawAerialGardensLowerBeforeArrival; 0x15D1E0 DrawAerialGardensLowerAfterArrival; 0x15A870 DrawAerialGardensLowerPosts; 0x15A4F0 DrawAerialGardensLowerUpperRailing; 0x15CFD0 MoveAerialGardensLowerArrivalDebris; 0x15A7C0 DrawAerialGardensLowerArrivalDebris;
  * 0x15B970 ResetAerialGardensLowerStones; 0x15F020 SpawnAerialGardensLowerStones; 0x15B9E0 DrawAerialGardensLowerStones;
  * 0x15E6F0 SwayAerialGardensLowerRailingInWind; 0x15E960 RenderAerialGardensLowerRopes; 0x15AC90 DrawAerialGardensLowerRailingSegment; 0x15B230 BreakAerialGardensLowerRailing; 0x15B050 CreateAerialGardensLowerRailingPiece (a function created there); 0x15ED30 MoveAerialGardensLowerRailingDebris; 0x15B4F0 DrawAerialGardensLowerRailingDebris;
  * 0x159F00 CreateAerialGardensLowerMorphs; 0x159FF0 AnimateAerialGardensLowerMorphs; 0x15A450 ResetAerialGardensLowerFlicker; 0x15CD80 DrawAerialGardensLowerFlicker; 0x159930 ScrollAerialGardensLowerWaterfalls; 0x15CB80 DrawAerialGardensLowerWaterfalls; 0x15A2F0 DrawAerialGardensLowerGlow; 0x15CA40 DrawAerialGardensLowerFountain;
* the upper's 0xA5:
  * 0x1528D0 ResetAerialGardensUpperFloater; 0x153F20 MoveAerialGardensUpperFloater; 0x152CA0 GetAerialGardensUpperFloaterCircleHit; 0x152B00 IntersectAerialGardensUpperFloaterCircle; 0x152990 DrawAerialGardensUpperFloater.

These names were already present and were left as they were:

* the four Init / UpdateAndDraw / Lifecycle callbacks;
* AerialGardensDayUpper_GetPropCollider;
* StageSurfaceSE_AerialGardensUpper / Lower;
* UnusedStage22_UpdateAndDraw.

Shared functions were not touched: 0x105380, 0x143B10, 0x1441B0, 0x144660, 0x102DC0,
0x14B010, 0x33780 and the HandleStageFallThrowMoves family. No DOA3 (Default.xbe) changes.

## Offscreen buffers and bloom (2026-12-23)

The rule for every stage is STAGE_IMPORT_GUIDE.md section 29. On this stage:

* **Offscreen buffers** (Xbox size x Reflection resolution):
  * The refracting water's targets, 256 x 256 (`d2s_rwater_create`).
  * DOA3's own water pass (`d2s_fx_water_init`): its guest targets.
* **Bloom**: none in DOA2U.
