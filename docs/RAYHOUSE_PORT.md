# Ray House (DOA2 Ultimate) as a DOA3 stage: research notes and status

Follows [STAGE_IMPORT_GUIDE.md](STAGE_IMPORT_GUIDE.md) and the shape of
[KOKUAN_PORT.md](KOKUAN_PORT.md). The port is implemented in
`doa3/src/game/recomp/rayhouse.c` (rh_boot returns 1); §9 lists what it does, what it
leaves out and the core changes it needs. Every DOA2U function and table named here is
renamed and commented in the DOA2.xbe Ghidra project (`RayHouse_*`, `g_abRayHouse*`,
`SetupGround_RayHouse`). The plate comments end with "doa3-recomp: <plan>" (research) or
"doa3-recomp: rayhouse.c" (ported).

Ray House is a nightclub / concert hall: one square ring (about 12 x 11.5) inside an
octagonal hall, with no falls, no props and no area changes. Most of the work is the
light show: a script-driven set of spotlights, beams with gobo projection, fixtures,
floor glows and a mirror ball. The fixtures and panels round the ring also break when a
fighter is splatted or wall-thrown into them (the effect is visual and sound only).

## Status

| Step | State | Where |
|---|---|---|
| 1 Files, T: names, a DOA3 id in 0x4E-0x5D, file row | done (rollback.486, shared-core pass): DOA3 id 0x56, select row 0x19 (singles and Tag), dmy.bin bank 39, dip switch RayHouse2U, skeleton rayhouse.c (rh_) with boot returning 0 (the stage stays off until it draws); STAGE_IMPORT_GUIDE.md 22 | d2s.c, doa2u_stage.c |
| 2 Ground, walls, floor (converter); 7-section dat | done (rollback.486): k_stage row; host test 2026-12-08: 389 x 389, 44 walls; dat 307,656 (sections 0-6); bank 631,228; 0x14 -> 10 for now. **the ground replayer needs three new instruction forms** (below) | doa2u_stage.c |
| 3 Stage Select row (both lists), art, flyby; reverb; lights, fog | shared core: k_g row 0x19 with D2S_LIST_BOTH, reverb rooms and the light / fog rows from DOA2.xbe (d2s.c); the stage's fog colour blend is rh_fog. Needs a hand test | d2s.c, rayhouse.c |
| 4 Sound: env_LT.wva (14 waves, 599,296 bytes) + 7 SE records / 40 emitters | shared core: SE_EMS 192, SE_RECS 64, the bigger stage SE bank (D2S_SE_BANK_MAX); the stage's one-shots (0x14B-0x14F) from rayhouse.c. Needs a hand test | d2s.c, rayhouse.c |
| 5 Stage code: the effect inventory below | done (2026-12-09): every fight / menu effect of §4 in rayhouse.c, rh_boot returns 1; cutscene scripts 0xE / 0xF left out (§9) | rayhouse.c |
| 6 Props | none: 0x6E3360 + 0x33 * 4 = 0 (checked at the right base, rollback.486; the second system 0x6E3480 is 0 too) | |
| 7 Wall breaks (fixtures and panels) | done, option A since 2026-12-20: the ring walls are DOA3's danger wall 0xC (the converter's danger-group rule, STAGE_IMPORT_GUIDE 27.2), so DOA3 gives state 4 for a triggered splat on them (with DOA2U's danger damage); rh_event takes over the wall (state 4), the wall throw, and a slam into a wall where DOA2U keeps it (`d2s_slam_wall_kept2u`, 0x105030). Option B (a plain splat near a DOA2U 0x14 wall within 1.5) missed hits and took others. Test runs log `[RAYHOUSE] wall event` | rayhouse.c |
| 8 Danger zones | none: no QueryStageBoundaryAndDangerWalls case, no fall walls, no damage floor | |
| 9 Replays | done, reworked 2026-12-22 (the record first ran then, see §6): rh_replay keeps the light show's frame and script, the RNG, the fixture states, panel counters, hinged frames, lift angle and the frame's break bits; the fight's end state is put back when the replay ends; seeks fast-forward from a checkpoint (§6, §9). Not yet seen in the game | rayhouse.c |
| 10 Online | off (as the other imported stages) | |

Test switch: `DOA3_RH_OFF` (hex) leaves out rh_late's effects, to see which one draws what:
1 fixture parts, 2 floor glows, 4 mirror ball, 8 floor pools, 0x10 beams, 0x20 glare, 0x40
glare sets. The autopilot's Story fights run script 0x10; DOA2U's training (the user's
reference, 2026-12-20) runs 0x11, and Ray House is not on Sparring's list yet, so the two
are not frame-for-frame comparable.

## 1. Identity

| | |
|---|---|
| STAGE_ID | `STAGE_ID_RAY_HOUSE` **0x33**, one area (SubStageID 0), no transitions, not linked to another stage id |
| Files | `StageFileIDs` 726 / 727 = datahdd.afs partition 1 entries **188 / 189**: `stage_LT.xpr` 6,031,360 bytes, `sLT_dat.bin` 307,780 bytes |
| Ambience bank | `GetVoiceBankFileId` mode 1 reads 0x693D90 + id * 2: file 1392 = `env_LT.wva` (datahdd.afs 418), 14 waves, **599,296 bytes** |
| Callbacks | `StageDrawFuncTables[0x33]` (0x6E2F78 + 0x33 * 0xC) -> 0x73D058: `RayHouse_Init` 0x1D3870, `RayHouse_UpdateAndDraw` 0x1D3A60, `RayHouse_Lifecycle` 0x1D3990 |
| Code | 0x1CA740-0x1D3B7F: 85 functions, about 37 KB (0x1D3B80 is Miyama's) |
| Props | none: 0x6E3360 + 0x33 * 4 = 0 (checked at the right base, rollback.486; the second system 0x6E3480 is 0 too) |
| Footsteps | `GetStageSurfaceType` 0x14A4C0 returns 0 for Ray House (ReturnZero): surface 0 everywhere |
| Reverb | rooms 80 / 154 (0x6E3128 + 0x33 * 8: room, slow-motion room) |
| Stage SE row | 0x7AD248 + 0x33 * 12 = {16, 22, 22}: records 329-335 (7), emitters 674-713 (40) |
| Flyby | 0x63FC90 + 0x33 * 8 -> list 0x63FC78, 1 entry |
| Start positions | default 0x693414 (Ray House is not in 0x693230) |
| Online name | 0x9B9E0 maps 0x33 to name index 0x13 ("THE RAY HOUSE"; subtitle sprites 0x1A200D0 / 0x1A200BA), used by 0x9BE40 / 0x9BB50 |

### The dat and the 0x48000 "limit"

> **Update (rollback.485):** the port now allocates 0x140000 per stage slot, with a 1 MB dat region (work area at base + 0x100000, preload cap 0x100000). Any DOA2U dat fits whole; see guide 5. The size problem below is history.

* Raw `sLT_dat.bin`: 307,780 bytes; 7 top-level sections. Section 0 is the ground
  (0x20, 303,548 bytes: grid at 0x38, 302,644 bytes; 44 wall vertices at 0x49E6C; wall
  definitions at 0x4A07C). Sections 1-6 (1200 / 600 / 600 / 600 / 600 / 600 bytes) are
  animation curves read by `RayHouse_LoadDatCurves` 0x1CE110: section 1 is 300 floats
  (a height), sections 2-6 are 300 u16 angles each. They drive the hinged objects
  (`RayHouse_UpdateHingedObjects` 0x1CE490). **The converter must keep sections 1-6.**
* Converted (LNK, walls without y, 7 sections): about **307,672 bytes**. LoadFile reads
  whole 0x800 sectors, so 309,248 bytes land in memory: **0x3800 (14,336) bytes past
  0x48000**.
* **What the limit is.** It is not a cap on the load. DOA3's `AllocateMemory` 0x8A9A0
  makes one `VirtualAlloc(0x88000)` block per stage slot and splits it (the loop at
  0x8AA96-0x8AACC):
  * `[1][slot*3]` (0x5A0D74 / 0x5A0D80) = base: the slot's dat buffer.
    `LoadStageFiles` 0x86120 (normal load) and `ProcessStagePreloadStep` 0x840D0 step 4
    (preload into the other bank) both load into this buffer. `LoadFile` 0x85C40 reads
    every sector of the file; it does no size check.
  * `[1][slot*3+1]` (0x5A0D78 / 0x5A0D84) = base + 0x48000: a 0x40000 work area for the
    slot. It is used only by DOA3's own per-stage init code, which runs from the stage
    switch in 0xE8290: for example 0xFE8A0, 0x108710, 0x1370B0, 0xEA640 and 0x135D70.
    I swept the generated code, and all 45 functions that read 0x5A0D78 / 0x5A0D84 are in
    DOA3's own stage code. d2s.c reads `A_SLOT_FILES` only for a log line.
  * The 0x48000 that the preload records is bookkeeping: `FUN_00083EC0` copies only when
    its destination is non-zero, and the stage's is 0.
* **Conclusion:** Ray House's dat overflows by 14 KB into its own slot's work area, in
  both the normal load and the preload. An imported stage never runs DOA3's per-stage
  init, so nothing else uses that area. The real cap is the 0x88000 block (557,056 bytes),
  so every DOA2U dat fits, Great Wall's 518,964 included. If the coordinator wants no
  overlap at all, it can enlarge the split at 0x8AABF (`ADD EAX,0x48000`). Nothing
  requires that. The guide's §5 ("not yet known whether the limit applies...") can be
  answered with this.

## 2. Stage Select

* **DOA2U's select table** 0x6E22A4: 22 entries of 0x18 bytes (+0xD the stage id). The
  first bytes hold the span table. `FUN_001357A0` picks a span:
  * span 1 = {16, 5} (Tag Battle, `IsTagBattle`, and Team Battle);
  * span 2 = {0, 21} (every other mode);
  * span 0 = {0, 16}.
* Ray House is **entry 19** (0x6E246C), so it falls in both span 1 and span 2. Its name
  sprite is 0x5004B and its preview is 0x5001D (sprite set 5, spStgsel).
* **Category: both** (singles and Tag / Team). DOA2U decides this in `FUN_001357A0`,
  from the span tables above.
* Random and automatic picks (`GetStageIDToLoad` 0xC7C80):
  * the singles Random list 0x692BD0 (21 stages) includes it;
  * `RandomTagStages` 0x692BC8 = {9, 0x37, 0x38, 0x33, 0x36, 0xFF} includes it;
  * Story uses StoryModeStageList (not Ray House); Survival is always Danger Zone. Watch
    and Battle Record have their own paths.
  * The port must add the new id to DOA3's singles Random pool and to its Tag Random
    pool.
* **Flyby:** list 0x63FC78 (1 entry). During the select scroll the stage runs the flyby
  light-show script: `RayHouse_SelectScript` 0x1CC320 picks script 0xE from 0x742C70 when
  not in a fight. Script 0x10 is the fight script, 0x11 is Training / attract, and 0xE /
  0xF are the cutscenes.
* **What differs from a fight during the scroll:**
  * the hazard and replay paths do not run;
  * the win-pose / menu sequence `RayHouse_WinposeSequence` 0x1CE210 (300 frames) runs in
    menus and win poses. It swings the hinged objects, shakes the camera (type 4 at frame
    0x11E), requests rumble 0x863 / 0x864 and plays SE records 0x14E / 0x14F.
  * The rumble and camera shake must be suppressed in the menu if DOA2U suppresses them
    there. That is not checked (an open question below).

## 3. Ground

* `SetupFloorAndWalls` 0x143B10 case 0x33 -> **`SetupGround_RayHouse` 0x1437F0** (0xBC
  bytes). There is one ground; `OtherWalls` 0xE0D64C = 0 and `OtherUndulationPtr` is the
  same grid. OtherData is not written.
* The grid: cell 0.1, **389 x 389** (0x185), x and z -19.4..19.4, ref y 0.
* **The ground replayer will fail.** `replay_ground` (doa2u_stage.c) handles only
  `F3 0F 10/11 modrm05` and `C7 05`. This function sets three values another way:
  * ReferenceY: `XORPS XMM0,XMM0` then `MOVSS [..],XMM0`;
  * the cell counts: `MOV EAX,0x185` then `MOV [0xE0D6AC],EAX` and `MOV [0xE0D6B0],EAX`
    (A3 moffs32).
  * The wall count (0x2C) is a `C7 05`.
  * Either the replayer gains `0F 57 C0` (xorps self -> 0), `B8+r imm32` and `A3 moffs32`
    (a shared-core change), or the descriptor supplies these values. The first is better:
    other stages may use the same forms.
* **Floor values:**

  | Value | Cells | Where | Behaviour in DOA2U | DOA3 |
  |---|---|---|---|---|
  | 0 | 13,665 | the ring, x -6.0..5.9, z -5.7..5.6 | normal ground, surface 0 | 0 |
  | 15 | 137,656 | outside the ring | outside (> 14) | 8 (outside; never reached: the ring is closed by full walls) |

  Heights: 1.0 everywhere, except 1,504 cells at 1.039, which form a raised decorative
  line pattern on the floor (a few mm). Keep the heights as they are. Nothing slips and
  nothing does damage.
* **Walls (44):**

  | DOA2U type | Count | What | DOA2U behaviour | Proposed DOA3 |
  |---|---|---|---|---|
  | 0x14 | 4 | the long ring walls: x +-6.07 (10 m long) and z +-5.76 (8.3 m), 4.01 tall | splat; DOA2U's fall-over type, so a triggered splat gives WallSplatState 4. That is kept (stage group 0x101B10) and breaks fixtures; there is **no fall** (Ray House is not in 0x101B80) | **0x18** if the break trigger uses DOA3's state 4 (option A, §5); else 10 (full splat) |
  | 0x1A | 20 | the corners and short sections at y 1.0 (height 0), plus degenerate vertical segments | always a low-wall splat | 0x14 (low) |
  | 0xFE | 20 | the outer octagon at about +-19.1 | outer bound | 0xFE |

  Check the chosen 0x18 / 10 against `IsFullWallSplatType` 0xAB240's default for an id
  over 0x4D (guide 8.4 step 4).

## 4. Effect inventory

Everything lives in the slot's stage work at 0xE311A0[slot]. The sub-blocks are taken
from the bump pointer 0xE311B0[slot] and hang off the work block at +0x60..+0x98:

| Offset | Holds |
|---|---|
| +0x00 | the base matrix World * T(0, 1, 0) |
| +0x40 / +0x44 / +0x48 | stage work, net flag, camera index |
| +0x4C | fighter fade (-0.2 while a Tag partner's entry plays, 0x8A8C7C; else +0.05) |
| +0x50 | beam vertex shader handle |
| +0x54 | camera fade rate (cut 1.0, else 0.1; 1.0 on a camera change) |
| +0x58 | glare texture scroll (-0.006 a frame) |
| +0x5C | particle pool header |
| +0x60 | 34 camera-fade scenery items (0x38 each, from 0x73D070) |
| +0x64 | 10 children / panels (0x3C each) |
| +0x68 | 2 hinged objects (0x60 each) |
| +0x70 | 4 light rigs (0x24 each, from 0x73D840) |
| +0x74 | 8 spotlights (0x58 each) |
| +0x78 | fog colour blend {u8 from, u8 to, t, rate} (rows of 0x73DEA4) |
| +0x7C | 4 light fades |
| +0x80 | the lift {y from, y to, t, rate, speed from, speed to, t2, rate2, angle, alpha} (presets 0x73D7E0) |
| +0x84 | 4 mirror-ball sparkles (0x20 each) |
| +0x88 | 10 fixtures |
| +0x8C | 24 floor glows (0x1C each) |
| +0x90 | 4 texture swaps (0x1C each) |
| +0x94 | 8 fixture glare sets (0x94 each) |
| +0x98 | 8 script threads (0x24 each), script id at +0x120 |

(The earlier names "SetFogPreset" 0x1CC6F0 / "UpdateFogBlend" 0x1CC7B0 / "ApplyFog"
0x1D37A0 work on the lift block +0x80; they are now `RayHouse_SetLiftPreset`,
`RayHouse_AdvanceLift`, `RayHouse_ResetLift`. The fog colour is +0x78.)

**Per frame**, `RayHouse_Tick` 0x1D35B0 (called from UpdateAndDraw) does the following:

1. `RayHouse_RunScripts` 0x1D1630.
2. `RayHouse_NetSyncStageState` 0x1D28A0 and `RayHouse_ReplaySyncStageState` 0x1D2B60.
3. Unless `StageAnimFrozen`:
   * `RayHouse_ProcessWallBreaks` 0x1D0200;
   * fog 0x1CC7B0;
   * light fades 0x1CDA90;
   * spotlights 0x1CD650;
   * the +0x80 blend and a UV scroll (-0.006 / frame);
   * mirror ball 0x1CB730;
   * fixture modes 0x1D1330;
   * texture swaps 0x1CDF30;
   * win-pose sequence 0x1CE210;
   * fixture colours 0x1CEA60;
   * particles 0x1D0BC0;
   * floor glows 0x1CF050.
4. It restores both fighters' GroundSlamType / WallSplatState from 0xE311A8.
5. On the slot's +0x87 reset, it stops the stage SEs listed at 0x73CFD8 (32 entries). An
   entry whose flag byte (+2) is set keeps playing between Team Battle rounds.

**Callbacks** (`RayHouse_RegisterCallbacks` 0x1D39D0):

* SetExtraEffectFunc 1 = `RayHouse_ExtraEffect1` 0x1D3730 (the mirror ball, floor pools
  and beams);
* SetExtraEffectFunc 3 = `RayHouse_ExtraEffect3` 0x1D3770 (glare, 0x1D13F0);
* SetExtraEffectFunc 5 = `StageFx_Callback276830Mode1` (shared post effect);
* `SetFighterDrawHook` = `RayHouse_FighterLightHook` 0x1D2EF0.

Init also calls `StageSlot_InitDownsampleTarget`. Lifecycle creates and releases the
beam vertex shader (program 0x73DF80) and the post-FX shaders.
`RayHouse_CopyTablesAndFlags` 0x1D3200 copies tables 0x73D070 / 0x73D840 / 0x73DF00 /
0x73E8C0 / 0x73E1F0 / 0x73F230 and sets render flags on objects 0x85-0x8A, 3, 0x98,
0x9B, 0x96, 0x97, 0x22, 0x92, 1, 8, 9, 4 and 5. Rule 9: take each object's blend, alpha
test and z write from those flags and the draw functions' SetBlendFunc calls.

| # | Effect | DOA2U | Fight / cutscene | Proposed DOA3 / host mechanism | Status |
|---|---|---|---|---|---|
| 1 | Light-show scripts: 8 threads, 0x11 opcodes; set the spotlights' and fixtures' modes, colours and timing | `RayHouse_RunScripts` 0x1D1630, `RayHouse_SeekScripts` 0x1D1BB0, opcodes 0x1CC220 / 0x1CC2A0, `RayHouse_ScriptCurrentEntry` 0x1CC500, `RayHouse_SelectScript` 0x1CC320, scripts `g_apRayHouseScripts` 0x742C70 | both (0xE flyby, 0x10 fight, 0x11 training / attract, 0xE / 0xF cutscenes) | port the interpreter 1:1 in rayhouse.c; read the scripts from DOA2.xbe; map DOA3's game state to DOA2U's script choice | done: scripts_run (1:1, scripts read from DOA2.xbe); script choice by DOA3's mode: Stage Select reel 0xE, Sparring (7 / 11) and attract 0x11, else 0x10. Cutscene scripts 0xE / 0xF left out (DOA2U Story intros; DOA3 runs its own). SeekScripts is a fast-forward of the frame logic (replays) |
| 2 | 8 moving spotlights (11 motion modes) | `RayHouse_UpdateSpotlights` 0x1CD650; modes 0x1CA850 / 0x1CA8B0 / 0x1CC930 / 0x1CCB10 / 0x1CCCB0 / 0x1CCE20 / 0x1CD010 / 0x1CD200 / 0x1CD2F0 / 0x1CD4F0; `RayHouse_AllocSpotlights` 0x1CD5F0, `RayHouse_ResetSpotlights` 0x1CA9D0; defaults 0x73DBE0, positions 0x73D950 (41), colours 0x73CF28 (11) | both | port 1:1 | done: spots_step, modes A-J 1:1 (colour index >= 11 leaves colour and intensity, as DOA2U) |
| 3 | Light rigs (4) | `RayHouse_DrawLightRigs` 0x1CA740 (objects 0x24, 0x93) | both | port 1:1 | done: draw_rigs (opaque 0x24 / 0x93) |
| 4 | Beams and gobo projection | `RayHouse_DrawBeamsAndGobos` 0x1CAB90: object 0x8A, the stage vertex shader (program 0x73DF80, constants 0x60-0x70), textures 0xEAAD20, additive | both | compile DOA2U's shader from DOA2.xbe at boot, as d2s_mirror's floor shader; draw through the host's shader path | done: late_beams, DOA2U's program 0x73DF80 with the declaration read from Lifecycle's code bytes (0x1D3391); constants c0-c16 as DOA2U; drawn after the scene. Needs a hand test (host shader path) |
| 5 | Beam glare and halo | `RayHouse_DrawGlareAndHalo` 0x1CF400 -> `RayHouse_DrawBeamGlare` 0x1CB3D0 (object 0x22, texture 0xEAAF9C, texture transform), `RayHouse_DrawBeamHalo` 0x1CB5D0 (object 0x92); extra effect 3 `RayHouse_DrawGlareExtra` 0x1D13F0 via `RayHouse_DrawAdditiveObject` 0x1CC0A0 (TFACTOR) | both | port 1:1; TFACTOR needs the guest combiners (marker as Koku An's 0xAF if the host approximation loses it) | done: late_glare (camera-space texgen, inverse view x 0.5, scroll) and late_glare_sets (texture 0xD, TFACTOR); after the scene |
| 6 | Mirror ball and sparkles | `RayHouse_DrawMirrorBall` 0x1CFA00 (objects 4, 5), `RayHouse_UpdateMirrorBallSparkles` 0x1CB730 | both | port 1:1 | done: late_mirror_ball, sparkles_step |
| 7 | Fog colour blend | `RayHouse_BlendFogColour` 0x1CD7D0 (0x73DEA4), `RayHouse_SetFogPreset` 0x1CC6F0 (0x73D7E0), `RayHouse_UpdateFogBlend` 0x1CC7B0, `RayHouse_ApplyFog` 0x1D37A0 (0x73D7F8) | both | the core's fog hook, values from DOA2.xbe | done: fog_colour -> rh_fog and d2s_fog_override (rows of 0x73DEA4 over the stage's fog row) |
| 8 | Light colour fades (4) | `RayHouse_ResetLightFades` 0x1CDA00, `RayHouse_UpdateLightFades` 0x1CDA90 (+0x7C) | both | port 1:1 | done: lfades_reset / lfades_step |
| 9 | Floor colour pools | `RayHouse_DrawFloorPools` 0x1CDC10 (object 3 with a UV scroll, objects 0x27 and 7) | both | port 1:1 | done: late_floor_pools (object 3, TFACTOR, u scrolled by the lift's turn); objects 0x27 / 7 queued in rh_draw. Object 3 is a colour-stream object (stride 0x18): its vertex alpha masks the swapped laser textures down to the pools (ALPHAOP MODULATE texture, diffuse). Since 2026-12-20 `d2s_mirror_object` draws it with FVF 0x142, as DOA2U's 0x287090 does. Under the effects' 0x112 its uv and alpha were garbage, which the user saw as "blending and tiling incorrectly": laser patterns tiled over every wall and floor. `DOA3_RH_OFF=8` isolated it. The glare cone 0x22 is a colour-stream object as well. |
| 10 | Random texture swaps and UV scroll | `RayHouse_RandomTextureSwaps` 0x1CDF30 (0x73E31C), `RayHouse_ReadUnlockFlags` 0x1CB140 (Bayman / Hitomi / Tengu unlocked); objects 0xA4 / 4 | both | port 1:1; the unlock gate is DOA3's unlock state or always on (coordinator's choice); host RNG | done: swaps_step; the unlock flags in DOA2.xbe's table are 0 (always open); stage RNG (kept in the replay) |
| 11 | Camera-fade scenery (34 items, 3 always opaque) | `RayHouse_DrawCameraFadeScenery` 0x1CC520 (0x73D070, 0x73D064) | both | port 1:1 | done: draw_scenery |
| 12 | Lift (object 0x25), fades when the camera y >= 9 | `RayHouse_DrawLift` 0x1CC850 | both | port 1:1 | done: draw_lift, lift_preset / lift_step |
| 13 | Two hinged swinging objects and 10 children, driven by the dat curves | `RayHouse_UpdateHingedObjects` 0x1CE490, `RayHouse_LoadDatCurves` 0x1CE110, `RayHouse_ResetHingedObjects` 0x1CB290 | both | port 1:1; the converter keeps dat sections 1-6 | done: draw_hinged (curves: dat sections 1-6 through d2s_fx_dat_section) |
| 14 | Win-pose / menu sequence (300 frames): camera shake type 4 at 0x11E, rumble 0x863 / 0x864, SE records 0x14E / 0x14F | `RayHouse_WinposeSequence` 0x1CE210 | win pose, menus | port; shake through DOA3's camera shake, rumble through RequestFighterRumble 0xBB440 (as Koku An) | partly: swing, frames and SEs 0x14E / 0x14F; the camera shake (type 4) and the rumble 0x863 / 0x864 left out (no DOA3 API in reach; §9) |
| 15 | 10 light fixtures (sub-objects by break state) and their colours | `RayHouse_DrawFixtures` 0x1CEBF0 (0x73E6F0, 20 per fixture), `RayHouse_UpdateFixtureColours` 0x1CEA60 | both | port 1:1 | done: draw_fixtures; TFACTOR parts drawn after the scene (late_fixture_parts) |
| 16 | Fixture modes (8) | `RayHouse_UpdateFixtureModes` 0x1D1330 -> 0x1D0C30 / 0x1D0DD0 / 0x1D0F70 / 0x1D1150, `RayHouse_ResetFixtures` 0x1CC000 | both | port 1:1 | done: fmodes_step (A-D) |
| 17 | 24 floor glows | `RayHouse_UpdateFloorGlows` 0x1CF050, `RayHouse_DrawFloorGlows` 0x1CF210, `RayHouse_ResetFloorGlows` 0x1CB2E0 | both | port 1:1 | done: glows_step, late_floor_glows. 0x286480 writes the glow's colour into its object's material Ambient (DOA2U +0x30, DOA3 +0x34) and the draw is lit (the stage pass): late_floor_glows does the same and draws each glow there and then (d2s_draw_now, the 2 objects are shared by the 24 glows), before fx_begin turns lighting off. (2026-12-20, the user: Ray House never looked right. The port had drawn them as texture x TFACTOR, unlit: full palette colours, the floor blown out white where they overlap.) |
| 18 | Fade objects | `RayHouse_DrawFadeObjects20_29` 0x1CB1B0 (0x20, 0x29), `RayHouse_DrawObject92Ring` 0x1CB360 (0x92 at 24 positions, 0x73EBB8), `RayHouse_DrawFadeObject94` 0x1CAA50 (0x94) | both | port 1:1 | done: draw_swaps, draw_ring, draw_heads |
| 19 | Particle pool (512 x 0x60, linked lists) | `RayHouse_ParticlePool_Create` 0x1D0B80, `_Reset` 0x1CBC50, `_SpawnA` 0x1CBD00 / `_SpawnRandomSpin` 0x1CBDF0 / `_SpawnFull` 0x1CBEB0 (inits 0x1CB920 / 0x1CB9C0 / 0x1CBA70), `_Update` 0x1D0A90 (`RayHouse_MoveParticle` 0x1D07D0), `_Tick` 0x1D0BC0, `_Draw` 0x1CBFB0 (`RayHouse_DrawParticle` 0x1CBB30) | fight | host-side pool in rayhouse.c | done: host pool of 512 (spawn_a / spawn_spin / spawn_full, particles_step, particles_draw); an eye-relative particle sets DOA2U's danger-KO flag 0x87D22C (0x1CBBAC), which is `d2s_danger_ko()` (DOA3's 0x5A25DC, rollback.493, STAGE_IMPORT_GUIDE.md 27.3) |
| 20 | Wall breaks: fixtures (state 0->3, debris, SE 0x14B / 0x14C at emitters 0x2A6 / 0x2A7), panels (a counter to 15 and a wobble), a shockwave (object 0x88), 192 sparks (0x85-0x87), SE 0x14D | `RayHouse_ProcessWallBreaks` 0x1D0200, `RayHouse_SpawnFixtureDebris` 0x1CFF80 (0x73EDF8, 64 sparks, object 0xA), wall points `g_abRayHouseWallPoints` 0x73EF60 (20 x 0x24), wobble 0x73E4C0 | fight | port; trigger as §5 | done: wall_break / fixture_debris through rh_event; SE 0x14B / 0x14C at the wall point; slam 2 path waits for the core change (§9) |
| 21 | Fighter lights from the two nearest wall points (lights 1 / 2) | `RayHouse_FighterLightHook` 0x1D2EF0 (ActiveLightDescs 0xDF44xx) | fight | the core's fighter-light proxy (GuestStage.fighter_lights), computed per fighter each frame | done with a limit: rh_fighter_lights; one proxy table serves both fighters, so light 1 + f is fighter f's nearest point (per-fighter hook: §9) |
| 22 | The stage's base lights and fog rows | the per-stage light / fog tables (guide §13: 0x6C9BF8 / 0x6C9318 / 0x6CF4B8 / 0x6D4D78 + 0x33 * stride; not dumped) | both | as Koku An (d2s.c lights / fog from DOA2.xbe) | shared core (d2s_tables); rayhouse.c starts from them |
| 23 | Post effect: downsample target and the shared callback in slot 5 | `StageSlot_InitDownsampleTarget` (Init), Lifecycle's post-FX shaders, `StageFx_Callback276830Mode1` | both | identify 0x276830 mode 1 first (open question); probably a glow / bloom: d3d8_post_glow if it matches | done: d2s_fx_glow(0.0, 1.0, 4) in rh_late (StageSlot_InitDownsampleTarget {4, 4, 0, 1.0}) |
| 24 | Reverb | rooms 80 / 154 | both | the core's room presets (d2s_area_room path, doa2u_room corrections) | shared core (k_g rooms) |
| 25 | Ambience and stage SEs: record 329 (the ambience loops), 330 (emitters 676-679), 331-333 (breaks), 334 / 335 (the light-on sequences), 0x14E / 0x14F (win pose); the SE stop list 0x73CFD8 at resets (the Team-round keep flag) | SE row {16, 22, 22}; `RayHouse_StageSEStopList` 0x73CFD8 | both | d2s SE interpreter; **needs SE_EMS >= 40 and the bigger bank** | SE records: shared core; one-shots 0x14B-0x14F from rayhouse.c; the stop list is the core's round reset (the Team keep flag: §9) |
| 26 | Render flags / table copies | `RayHouse_CopyTablesAndFlags` 0x1D3200 | both | port 1:1 (rule 9) | done: stage_load (render flags, object 1's spheres x20) |
| 27 | Hidden-stage BGM and announcer quirks | BGM table 0x692C04 instead of 0x692BE8 (0xC5440 / 0xC58B0 / 0xC8240); system-voice set 7 forced (FUN_000FBCC0, 0x6A79D4) | fight | coordinator's choice (DOA3 has its own BGM / announcer); listed for completeness | done (2026-12-20, `recomp/d2s_audio.c`): DOA3's theme pick goes to DOA2U's remix where the character has one, and the announcer is set 7 (`lt_*`); STAGE_IMPORT_GUIDE 13.5 |

27 rows.

## 5. Interaction rules and danger zones

I surveyed every DOA2U function that compares with 0x33 or switches on the stage
(including the switches on byte parameters such as 0x101B10). These rules test Ray
House:

| Rule | DOA2U | DOA3 | Plan |
|---|---|---|---|
| Stage group "keep WallSplatState 4; keep GroundSlamType 2 near a 0x14 / 0x15 / 0x26 wall" | `FUN_00101B10` (group 2, 9, 0xD, 0x14, 0x18, 0x1F, 0x21, 0x25, 0x29, 0x2A, 0x31, 0x33, 0x38; 5 in sub 1), used in ProcessWallSplatAndSlamEffects 0x107B60 | 0xA8B10: slam 2 is kept only for the switch at 0xA8B57 (table 0xA8DAB, ids 0x35-0x4D: Iron Hell, Danger Zone, Pancratium, X-Octagon, Aqua Palace 5; DOATEC inside mode 1) and the beach / forest / snow prop stages; state 4 is kept only where `CheckStageFallOverAllowed` approves | needed for the break trigger (below) |
| Break trigger (the hazard) | `RayHouse_ProcessWallBreaks` 0x1D0200: WallSplatState == 4, GroundSlamType == 2 or the wall-throw flag 0xDF3DB4[f] (from ComputeWallSplatTriggers 0x1025D0) | Player +0x40 == 4, +0x62 == 2, the wall-throw flag (DOA3 0xA6D90 twin; 0x9B2898 per Koku An's notes) | see options below |
| Splat state from a wall hit | ClassifyWallSplatOnWallHit 0x103E30: a triggered splat on a fall-over type (0x14) gives 4, others 1 | 0xA8EC0 (4 on DOA3 0xC / 0xD / 0x18) | wall mapping in §3 |
| BGM, announcer | 0xC5440 / 0xC58B0 / 0xC8240, 0xFBCC0 | — | effect row 27 |

**Not Ray House:** 0x101C70; `IsStageFallOverWallAllowed` 0x101B80;
`CheckSecondaryFallOverStage` 0x101C00; `QueryStageBoundaryAndDangerWalls` 0x105380 (no
case, so no fall edges and no move-dependent boundaries); the stage-fall throw table
0x69EED8; the start-position table 0x693230; `GetNextTransitionID` 0x1441B0. There are
**no danger zones**: no fall, no damage floor, no damage wall, no slippery floor.

**Break trigger options** (the coordinator decides):

* **A (DOA3 does the work).** Map 0x14 -> DOA3 0x18, so 0xA8EC0 produces state 4 on the
  long walls. Hand-edit 0xA8B10 so the new id keeps state 4 (DOA2U's 0x101B10 group) and
  keeps slam 2 (add it beside Danger Zone in the 0xA8B57 switch, which today covers only
  0x35-0x4D). Make sure `CheckStageFallOverAllowed` / 0xABAE0 / 0xABB40 do **not** approve
  it, so there is no fall.
  * Risk: DOA3's reaction code (0xA7990) may treat state 4 differently from DOA2U's
    0x107550. Check what both games do with state 4 on a non-fall stage before choosing.
* **B (host only).** Keep 0x14 -> 10. In rayhouse.c, sample DOA3's own wall-hit results
  each frame before 0xA8B10 clears them: a triggered splat on a ring long wall (0xA8EC0's
  trigger), +0x62 == 2 and the wall-throw flag. Then run the break logic on those.
  * This does not touch the reaction code. It also does not need 0x18's stage-dependent
    reading in `IsFullWallSplatType`.
* Either way, `RayHouse_Tick` restores the fighters' bytes after the breaks (0xE311A8),
  so the hazard never changes the fight: keep it that way.

## 6. Replays

DOA2U records the stage state into each replay frame and plays it back:
`RayHouse_ReplaySyncStageState` 0x1D2B60, with `RayHouse_NetSyncStageState` 0x1D28A0 as
the online twin.

| ReplayData | Holds |
|---|---|
| +0x44 | the lift's rotation angle ((+0x80)+0x20, `RayHouse_AdvanceLift` 0x1CC7B0; earlier notes called it the fog blend) |
| +0x48 | thread 0's frame counter ((+0x98)+4) |
| +0x4C | script id ((+0x98)+0x120) |
| +0x4D-0x4F | the 10 fixtures' break states (2 bits each); per fighter, a bit for slam 2 and a bit for splat 4 / wall throw |

* **In playback** (BATTLE_STATE_REPLAY, or OVER with 0x875C10 == 4; frame pointer
  0x8A7EDC), DOA2U restores the fixture states and re-injects the trigger bits into
  GroundSlamType / WallSplatState, so breaks happen at the same frame. On a seek or fast
  forward (0x8A7ED5 / 0x8A7ED4 / 0x8A7BE1 / 0x8A7C94) it re-seeks the scripts
  (`RayHouse_SeekScripts` 0x1D1BB0) and resets the particle pool (0x1D0BC0).
* DOA2U writes the record in `RayHouse_Tick` before the wall breaks, so it holds the
  pre-break fixture states with that frame's trigger bits; it keeps no hinged frame, panel
  counter, sparkle, texture swap or RNG. At REPLAY DOA2U raises the stage's +0x87 reset
  (ResetStageFrameFlags 0x14C280, the core's note), so those run on from the reset in its
  replay (the hinged swing is zeroed there, 0x1CE210); the particle pool resets on +0x87 and on
  every backwards frame (`RayHouse_ParticlePool_Tick` 0x1D0BC0), the sparkles on +0x87
  (0x1CB730). `RayHouse_SeekScripts` is itself a fast-forward: a shadow pass finds each
  thread's loop marks, then the threads run to frame modulo their loop.
* DOA3 records per frame and does not re-run the fight (STAGE_SELECTION_AND_REPLAY.md 5.1).
  The fighters come back from DOA3's records; the stage's state comes from rayhouse.c's
  own 32-byte record (§9). Until 2026-12-22 the core never saved a record for an imported
  stage (its save was hooked on Lorelei's writer 0x104090), so rh_replay's playback first
  ran then.

### 6.1 The port's replay (2026-12-22)

* **Save** (d2s_draw_current, after the stage's frame): the record of §9. It is written
  after the update, so a frame's break bits and their result (the new fixture state)
  share one record.
* **Replay start**: the core raises the round reset at the first played frame (DOA2U's
  +0x87 at REPLAY). Before it is taken, rh_draw keeps the fight's last frame aside (a
  `Snap`: spots, fades, sparkles, fixtures, glows, glare sets, threads, hinged rigs and
  panels, fog blend, lift, script id and frame, glare scroll, RNG). The first record's
  bytes arrive before the reset (logic before draw) and survive it (`s_rp` is not reset).
  `script_choice` is not random (DOA3's mode); the seek takes the recorded id anyway.
* **Each played record** (`replay_frame`): a record at most 8 frames ahead steps the
  logic to it, the record's break bits set off on the last step (fixture states before
  it are the previous record's, so the crack / debris choice is the fight's); a repeat
  (the 0.5 -> 1 speed ramp) steps nothing and sets nothing off. A jump further, or back,
  seeks (fast-forward, no particles, sounds or swaps) and leaves the record's break bits
  out: their effect began before the frame shown; the particles are cleared (DOA2U does
  on backwards frames). Then the recorded fixture states, panel counters, hinged frames,
  lift angle and RNG are put back. The RNG is the record's post-frame state, put back
  after the step, so the next record's sparkles, swaps and break sparks draw the fight's
  numbers (the particles' flicker, drawn last, may differ).
* **Seek checkpoint**: each seek keeps the state 600 frames before its target; a rewind
  (a seek every played frame) fast-forwards from there, not from the round's start.
  Dropped at every round reset.
* **Replay end** (the first draw out of phase 3): the fight's last frame is put back, so
  the result / win pose goes on from the fight's end whatever the replay showed (skipped,
  rewound, records missing). The hinged rigs' frames are the fight's: a deciding win pose
  rises them once (0x864, SE 0x14F); a round's result does not bring them down again
  (0x14E, shake 4 and 0x863 at 0x11E), which it would from a reset (frame 0). The
  particles and texture swaps go on from the replay.
* **No live detection in replays**: `rh_event` returns in phase 3 (the core's events are
  fight-only too); the stage never writes the fighters.
* **Left out**: the texture swaps (4 timers and textures, not in DOA2U's record either:
  they pick with the recorded RNG, but their timers and textures carry on from the
  fight's end, so a swap changes at another moment than in the fight); the hinged
  swing (the panels' wobble) is rebuilt by the replayed slam bits, not recorded; a break
  whose record is a seek's target is not set off (its debris began before the frame
  shown); breaks in records the replay skips over are lost.

## 7. Risks, open questions, plan, effort

**Risks / open questions**

1. **Sound memory.** env_LT.wva (599,296 bytes) is bigger than DOA3's stage SE slot
   (0x36000; static buffers 0x946320 / 0x97C320). Writing past it would run into the
   fighter work memory at 0x9B2320+.
   * DOA2U's stage slots 5 / 6 are about 0x96040 each (pointer table 0x6A2528: 0xBADFE0,
     0xC44020).
   * DOA3 plays from the bank pointers 0x2D3E7C + slot * 4 (slot 5 = 0x2D3E90, slot 6 =
     0x2D3E94).
   * Shared-core fix: at boot, d2s repoints those two at larger buffers (>= 0x96040) from
     the low heap, and `build_se_bank` / `SE_BANK_MAX` (0x36000, doa2u_stage.c line 716)
     grows to match.
2. **SE emitters.** Ray House's SE row has 40 emitters; d2s.c's `SE_EMS` is 12
   (`se_tables_load` would truncate or reject). Raise it to >= 40. SE_RECS 8 covers its
   7 records. Every emitter is se 0x40xx with view 0, so the load check passes.
3. **Ground replayer** forms (§3).
4. **Break trigger** (§5): option A or B. Under A, check DOA3's state-4 reactions on a
   non-fall stage.
5. Not identified: `StageFx_Callback276830Mode1` (extra effect 5) and the post-FX
   shaders Lifecycle creates. Identify them before choosing a host mechanism.
6. Not checked: whether the win-pose sequence's camera shake and rumble also fire in the
   Stage Select scroll and menus (0x1CE210 runs there).
7. The light / fog / fighter-light rows for 0x33 (guide §13) were not dumped.
8. The beam shader (0x73DF80) needs the host to accept a DOA2U vertex shader with
   constants 0x60-0x70; d2s_mirror's floor shader is the precedent.

**Ordered plan**

1. Shared core:
   * the replayer gains xorps / mov r32,imm32 / mov moffs32,eax;
   * `SE_EMS` >= 40;
   * larger stage SE bank buffers (repoint 0x2D3E90 / 0x2D3E94) and `SE_BANK_MAX`;
   * the converter keeps all 7 dat sections.
2. Files: a free id in 0x4E-0x5D (the coordinator assigns), T: names, the file row,
   HandleStageDataLoaded, the dat (fits: §1).
3. Ground and walls (0x14 per option A / B, 0x1A -> 0x14, 0xFE kept; floor 0 -> 0,
   15 -> 8). Check with the autopilot that the ring is closed and the corners splat low.
4. Stage Select: a row in both the singles and the Tag lists; art 0x5004B / 0x5001D;
   flyby; Random pools for both.
5. Sound: bank, records 329-335, ambience, the stop list with its Team keep flag; reverb
   80 / 154.
6. rayhouse.c, step by step:
   * work block and resets;
   * the script interpreter and the script choice;
   * spotlights, rigs, fixtures, floor glows and pools;
   * fog and light fades;
   * scenery fades, lift, hinged objects (dat curves);
   * mirror ball;
   * beams (shader), glare and halo;
   * texture swaps;
   * the post effect;
   * fighter lights.
7. Wall breaks and particles, with the chosen trigger.
8. The win-pose sequence (shake, rumble, SEs).
9. Replays (§6).
10. Hand checks: the scripted light show against DOA2U in a fight, the Stage Select scroll
    and a win pose; breaks from splats, slams and wall throws; a replay with breaks.

**Effort:** 37 KB of stage code in 85 functions, close to Koku An's size (82 functions)
but without its fall. The shared-core changes are about a day. The light show (scripts,
spotlights, beams with a shader, fixtures) is the bulk: 3-5 working sessions. Breaks,
particles and replays take 1-2 more.

## 8. Shared-function notes for the coordinator

* **Guide §5 (dat limit):** answered above. 0x48000 is the split of each slot's 0x88000
  block (`AllocateMemory` 0x8A9A0, comment at 0x8AABF in Default.xbe). Past it is the
  slot's DOA3-only stage work area. The normal load and the preload use the same buffer.
  The hard cap is 0x88000.
* **Guide's Stage Select "14 rows":** DOA2U's table 0x6E22A4 has 21 stages plus Random
  (22 entries). Span 1 = {16, 5} (Tag / Team), span 2 = {0, 21}, span 0 = {0, 16}
  (`FUN_001357A0`). Several stages, Ray House among them, are in both.
* **`replay_ground`** needs `0F 57 C0` (xorps xmm0,xmm0 -> the next movss stores 0),
  `B8+r imm32` (track the register) and `A3 moffs32` (mov [abs],eax). Ray House's setup
  0x1437F0 uses all three.
* **d2s SE limits:** `SE_EMS` 12 is too small for Ray House (40). The stage SE bank
  buffers (DOA3 0x36000 at 0x946320 / 0x97C320) are too small for env_LT.wva (599,296).
  Other big env banks probably need the same change; DOA2U sizes its own slots at about
  0x96040.
* **0x101B10** (DOA2U stage group, used in 0x107B60): 2, 9, 0xD, 0x14, 0x18, 0x1F,
  0x21, 0x25, 0x29, 0x2A, 0x31, 0x33, 0x38 (5 in sub 1). Any imported stage in this group
  needs DOA3's 0xA8B10 to keep state 4 / slam 2 for its new id, or a host-side trigger.
  The 0xA8B57 switch covers only ids 0x35-0x4D.
* **0x105380:** no Ray House case.
* **0x14A4C0** (GetStageSurfaceType): Ray House returns 0 (ReturnZero).
* **BGM / announcer:** 0xC5440 / 0xC58B0 / 0xC8240 use the alternate per-fighter BGM table
  0x692C04 on Ray House (normal 0x692BE8); 0xFBCC0 forces system-voice set 7 (0x6A79D4)
  there, ignoring the SystemVoice option.
  * The tracks are DOA2U's bgm.afs entries (the entry number is the track): 0x692C04 gives
    49-63, `rmx_ks.adx` ... `rmx_ko.adx`. `rmx_ko.adx` (Hitomi) is byte for byte her normal
    track 14, so she has no remix. Fighters with no entry get 5 (Leon's normal theme, the
    table's filler).
  * Set 7 is voice.afs 404-416, `lt_getready` ... `lt_congra` ("LT" is Ray House's file
    code): the stage's own announcer. `lt_getready` (404) and `lt_fight` (405) are the same
    bytes, the whole "Get ready... Fight!" line, and DOA2U only ever plays getready
    (FUN_000CD740). DOA3's separate fight call is left out there, so the line plays once.
  * Ported 2026-12-20 (`recomp/d2s_audio.c`, STAGE_IMPORT_GUIDE 13.5). DOA3 still picks
    whose theme plays; a character with a remix gets it, anyone else keeps the DOA3 theme
    (the user's rule). Remixed: DOA3 tracks 0-12 (Kasumi, Lei Fang, Gen Fu, Zack, Tengu,
    Leon, Jann Lee, Tina, Bass, Hayabusa, Ayane, Helena, Hayate).
* **Random pools:** singles 0x692BD0 (21 stages), Tag 0x692BC8 = {9, 0x37, 0x38, 0x33,
  0x36}.
* Not touched: plate comments of 0x105380, 0x143B10, 0x10B960, 0x101B10, 0x107B60 and
  DOA3 0xAA8C0 / 0xA8B10. The only DOA3 write is a pre-comment at 0x8AABF.

## 9. The port (rayhouse.c, 2026-12-09)

**Entry points** (d2s.c k_g row 0x19): `rh_boot`, `rh_draw`, `rh_surface` (0
everywhere), `rh_fog`, `rh_fighter_lights`, `rh_late`, `rh_event`, `rh_replay`.
`rh_boot` reads every table from DOA2.xbe (§4 addresses), checks the beams' declaration
in Lifecycle's code bytes and the shader header, and returns 1.

**Frame order** (rh_draw = UpdateAndDraw 0x1D3A60):
1. A new xpr: render flags, object 1's spheres x20, the dat curves, the texture swaps,
   the beam shader. A round reset (d2s_take_reset): Init 0x1D3870, with the script chosen
   for DOA3's mode.
2. The camera rate (+0x54), the fighter fade (+0x4C), the base matrix.
3. Unless paused, the frame's logic (Tick 0x1D35B0): scripts, the pending wall breaks,
   lift, light fades, spots, fog blend, glare scroll, sparkles, glare sets, texture swaps,
   the hinged sequence, fixture colours, particles, floor glows. In the KO replay the
   logic runs only on recorded frames (below).
4. The draws: fog colour, scenery, rigs, spot heads, lift, swap objects, hinged rigs and
   panels, fixtures, the 0x92 ring, particles, pool objects 0x27 / 7.
5. The floor glows, still in the draw. Extra effect 1 (`rh_fx1`, before the fighters' hair):
   the fixtures' TFACTOR parts, mirror ball and sparkles, floor pools (0x27 / 7 last), beams.
   Extra effect 3 (`rh_fx3`): glare / halo, glare sets. `rh_late`: the glow. (Until
   2026-12-23 all of it ran after the frame's last list.)
   These are drawn immediately through DOA3's calls (d2s_mirror_object under saved and
   restored states) because they need TFACTOR, a texture transform or the beam shader.

**Wall breaks (option A, 2026-12-20).** The ring walls are DOA3 0xC, so DOA3's own
state 4 stands for DOA2U's: `D2S_EV_OVER_WALL` and `D2S_EV_WALL_THROW` take the
"WallSplatState 4 / wall-throw" path; `D2S_EV_SLAM_WALL` takes the slam-2 path when
`d2s_slam_wall_kept2u` says DOA2U keeps it. A plain splat (state 1) breaks nothing, as
in DOA2U. Host test (2 Story fights): 7 state-4 hits, all on the ring walls, 7 breaks.
The stage code never writes the fighter's state; the state-4 reaction and its danger
damage are DOA3's, with DOA2U's values.

**The break SEs (fixed 2026-12-20).** Records 331-333 (0x14B / 0x14C / 0x14D) play the
hit (0x4000 or 0x4001, with the screen-side 0x4004 / 0x4005 for 331 / 332). Then a
RandomPick restarts one of the two music loops, 680 / 681 (0x4006 / 0x4007). The core's
SE loader cut every script at its first RandomPick (STAGE_IMPORT_GUIDE 13.2), so these
records stopped inside their surround branch: the breaks were silent. Probe:
`DOA3_D2S_HIT=60,0,5.0,0,4.0` (the probe runs on every imported stage now) puts P1 against
the far ring wall. Its slams and state-4 hits play 0x4001 and switch the loop.

**Replay record** (32 bytes, written after the frame's update): +0 the light show's
frame, +4 script id, +5..+7 the 10 fixtures' states after the frame (2 bits), +8 the
stage RNG after the frame, +12 the frame's break bits (per fighter: bit 0 splat 4 / over
the wall / wall throw, bit 1 slam 2), +13 / +15 the hinged frames, +17..+21 the panel
counters (4 bits), +22 the lift angle, +26..+31 free. Playback, seeks, the checkpoint and
the end-of-replay restore: §6.1. Slow motion repeats a record without stepping.

**Left out** (each with its reason):
* Cutscene scripts 0xE / 0xF and the main-menu re-selection: DOA2U's Story intros and
  menu background; DOA3 runs its own intros and has no stage behind its menus.
* (Done, not left out.) The win pose's camera shake has used `d2s_fx_shake_set(4)`
  since rollback.488. Since rollback.490 its rumbles go through the shared
  `d2s_fx_rumble` (STAGE_IMPORT_GUIDE 25.4): 0x863 on the four pads when the rigs come
  down (not in replays), and 0x864 when they rise.
* The fighter fade's Tag-entry dimming (0x8A8C7C): no DOA3 flag found; the fade stays 1.
* The SE stop list's Team keep flag: the core's round reset stops every emitter.
* DOA2U's net sync (NetSyncStageState): online is off for imported stages.
* DOA2U's restore of the fighters' GroundSlamType / WallSplatState (0xE311A8): rayhouse.c
  never writes them.

**Core changes** (all three made; this list is kept for the record):
items 1 and 2 by rollback.488 (`d2s_slam_wall_seen` in 0xA8B10 feeds `rh_event`;
`rh_fighter_lights` is the k_g row's fighter-light hook), item 3 by rollback.488 / 490.
1. **Slam 2 before 0xA8B10 clears it.** 0xA8B10 zeroes Player +0x62 == 2 unless the
   fighter is next to a DOA3 0xC / 0xD / 0x18 wall; Ray House's walls are 10, so
   `D2S_EV_SLAM_WALL` never fires there. Proposed: in d2s.c's events frame (or a gen hand
   edit at the top of 0xA8B10), when `d2s_danger_stage()` is true for the current
   imported stage, read +0x62 for both fighters before 0xA8B10 runs and fire
   `k_g[s].event(f, D2S_EV_SLAM_WALL, wall2u)` on its 0 -> 2 edge, as the other events.
2. **Per-fighter fighter lights.** DOA2U's `SetFighterDrawHook` sets lights 1 / 2 per
   fighter as it is drawn. Proposed: a GuestStage field
   `void (*fighter_light_hook)(int f, uint32_t *descs22x4)` called by
   d2s_fighter_lights_enter's proxy for each fighter's draw (around DOA3's per-fighter
   light setup), so rayhouse.c can give each fighter its own two points.
3. **Camera shake and rumble.** Proposed: `void d2s_camera_shake(int type)` (DOA3's
   equivalent of Battle::Cameras::SetShake on the active camera) and
   `void d2s_rumble(int pattern)` over RequestFighterRumble 0xBB440 (as Koku An), both
   doing nothing in replays. rayhouse.c would call them at hinged frame 0x11E (type 4,
   0x863) and on the count-down's start (0x864).
4. (Optional) The SE stop list's Team keep flag: let a stage mark records that survive a
   Team Battle round reset (DOA2U 0x73CFD8 entries with byte +2 set).

**Hand tests** (DOA3_SINGLE_WINDOW=0, Logging=1; the stage's log tag is `[rayhouse]`):
1. Boot log: `[rayhouse] boot: ready (scripts 18, swap sets 15)`.
2. Stage Select: Ray House in the singles and Tag lists; the reel shows the flyby light
   show (script 0xE).
3. A fight: the light show runs (spots move and change colour, beams with gobos on the
   floor, glare on the lamps facing the camera, mirror ball sparkles when the ball
   spot is on, floor pools and glows, the lift turns), the fog colour drifts.
4. The fixtures fade in from black over the first second of each round; SE 0x14E at the
   round start as the rigs come down.
5. Splat a fighter into a long wall's fixture twice: a crack sound (0x14B), then debris
   and sparks with 0x14C; each hit gives the shockwave, 192 sparks and 0x14D. Over-the-
   wall and wall throws do the same. Panels (short walls): sparks, no wobble (the wobble
   is slam-2 only: core change 1).
6. The KO replay (§6.1). Use a round of 20 s or more with a fixture splat (state 4 /
   over the wall) in its last 4 s, then let the replay play through:
   * the light show (spot colours and positions, beams, fog colour, lift turn) is the
     fight's at each frame, not restarted from the round's start nor frozen;
   * the fixture is whole (or cracked, as before the hit) until the replayed hit, then
     breaks at that frame with the shockwave, sparks and debris; no break where none was;
   * the slow-motion start shows no double breaks; holding rewind goes back smoothly
     (no stutter), the fixture whole again before its hit;
   * with `DOA3_D2S_TEST`, the log has `the KO replay starts`, the core's `replay: record
     ... kept` lines, and `[rayhouse] the replay ended: the fight's end state back`.
   After the replay: a round's result (not deciding) has no 0x14E, camera shake or 0x863
   rumble; the deciding win pose raises the rigs once with 0x14F and one 0x864 rumble.
   Repeat with the replay skipped at once (A / START): the same result screen.
7. The final win pose: the rigs rise back with 0x14F.
8. Fighter lights: a fighter near a wall is lit blue-white from it.
9. Pause: everything holds.

## Tag jump-in (rollback.492)

DOA2U's Tag jump-in row for this stage (`g_abTagJumpInRows` 0x6AD790, stage 0x33): radius
5.8, 14 points at 0x6AD190. In a Tag fight, the incoming fighter jumps in from the point nearest
DOA3's aim. The core copies the row into DOA3's table under the stage's DOA3 id
(`tag_jumpins`, d2s.c; STAGE_IMPORT_GUIDE.md 27.1). Before this the jump-in used DOA3's
wall fallback: 0.6 outside the nearest wall, at floor + 3.

## Wall-hit sounds (rollback.492)

Ray House's wall sounds are its break records. DOA2U has no other wall-hit sound, and
`FUN_0014A380` has no Ray House case.

| Record | Sound | When |
|---|---|---|
| 331 (0x14B) | the crash 676, the fixture 678 | a fixture's first break |
| 332 (0x14C) | the crash 676, the fixture 679 | its second break |
| 333 (0x14D) | the crash 677 | every break event |

Each record then plays a crowd voice, 680 or 681 at random, and halts until it is
triggered again.

**The fix.** DOA2U moves emitter 0x2A6 / 0x2A7 (678 / 679) to the wall point before it
triggers the record (0x1D0200, FUN_0026A800). The port moved the record's current
emitter instead, which is the crash 676. Now `d2s_se_emitter_pos` sets 678 / 679, as
DOA2U does.

**Host test** (Story CPU fights, about 4 minutes):

* 19 break events;
* 12 fixture sounds (331 / 332);
* 19 crash sounds (333).

The trigger, a splat on a ring wall that was DOA2U 0x14 or a slam into a wall, works
as described in §9.

## Offscreen buffers and bloom (2026-12-23)

The rule for every stage is STAGE_IMPORT_GUIDE.md section 29. On this stage:

* **Offscreen buffers** (Xbox size x Reflection resolution):
  * None besides the bloom's.
* **Bloom**: DOA2U's {div 4, threshold 0, TFACTOR 1.0}, slot 5 (0x25EF80, Init 0x1D3968). Ported.
