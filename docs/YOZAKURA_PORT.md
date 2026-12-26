# Yozakura (DOA2 Ultimate) as a DOA3 stage: research notes and plan

Every address below has also been written to the Ghidra projects (names and
plate comments) so the two stay in step.

Porting another DOA2U stage: [STAGE_IMPORT_GUIDE.md](STAGE_IMPORT_GUIDE.md)
(every step, table and hook, generalised from this port).

## Status (rollback.480)

Playable offline: the stage loads, is picked from Stage Select (single fights,
dip switch on), and fights run on it at full speed.

| Step | State | Where |
|---|---|---|
| 1 Dip switch `Yozakura2U` | done (fixed off in netplay) | dip_switches.c |
| 2 Import of datahdd.afs and DOA2.xbe | done: the DOA2U import copies whichever of the three archives and DOA2.xbe (8,228,864 bytes, from the disc's root) are missing; Remove deletes them all | doa3_ui.cpp `d2imp`, doa2u_xbe.c |
| 3 Files `@2stgNC.xpr` / `@2sNC_dat.bin` | done: memory-file provider, converted on first open | doa2u_stage.c |
| 4 Stage id 0x58, file row, select row | done; name and preview are DOA2U's own (below), world map place Forest's (Japan) | yozakura.c `yoz_names_init`, `stage_select_art` |
| 5 Converter | done: objects re-laid; dat as an LNK with 7 sections (0: main ground, 6: the bridge) | doa2u_stage.c |
| 6 Stage code | partly: ground, lights, fighter lights, fog, scenery with visibility fades, fade props (lit), wind, falling and kicked-up petals (own render list), the river (surface, UV scroll, floating petals, reflection, ripples), glow, the cherry trees as stage props (blossom shower). **2026-12-12, the user's choice:** the river always renders. DOA2U shows the rippling water 0xA8 (and its reflection, surface 0xAA, floating petals, ripples) only while the eye is at z < -8 and the river's sphere is in view or the camera looks down, fading over 20 frames and drawing the still 0xA9 otherwise; `update_groups` now holds the river fully on (the DOA2U rule is in its comment) | yozakura.c, recomp_manual.c overrides |
| 6b Sound | done: DOA2U's stage bank (env_NC.wva + its footstep waves from game_se.wva, built from datahdd.afs), its ambience scripts (two loops, the river fading with distance) and wall-splat thud, its footsteps by surface | doa2u_stage.c `build_se_bank`, yozakura.c (sounds), recomp_manual.c 0x85C40 / 0x99B30 |
| 6c Walls and floor | done: DOA2U's wall kinds (no-splat walls, full walls, the bridge's low rails cut from its posts at DOA2U's 1.2) and floor values (the paving inside the ring). The rails behave as DOA3's half-walls by the user's decision (2026-12-08): the first hit gives the close splat (slump), the next the bend over the rail; the earlier hand edit 0xA7EA7 (DOA2U's bend on every hit) is removed. Yozakura is in DOA2U's secondary fall-over group (0x101C00), so a thrown fighter meets its walls as there (`d2s_secondary`, gen edits in 0xA7990 / 0xA8B10 / 0xABA50) | doa2u_stage.c `ground_out`, d2s.c `d2s_secondary` |
| 6d Danger zones / boundaries | done (2026-12-08) through DOA3's own rule 0xAA8C0. DOA2U's Yozakura case in `QueryStageBoundaryAndDangerWalls` 0x105380 is move-dependent only: polyline boundaries, wall type 0x11, picked by the opponent's move (5 sets at 0x440A38 for match 1, 4 at `*0x6A8070` for 2 / 3). DOA3's airborne-throw lists 0x2D2F40 / 0x2D2F90 stand in for DOA2U's lists. Air throws always meet the 2 / 3 group (the user's rule), so that group is ported: the 4 sets at `*0x6A8070` (0x440A40) are read from the player's DOA2.xbe at boot (d2s.c `move_bounds_src`, rollback.484). Their hit region is the band under the bridge (z -8.63..-2.53, x -4.8..5), the far edge (z < -21) and a post at x -12..-10.4. A forced test, with the lists skipped, stopped the fighters at z -2.50. A hand test with a listed air throw is still to do | d2s.c, gen 0xAA8C0, STAGE_IMPORT_GUIDE.md 0.1, 8.6 |
| 6e Replays (guide rule 10, section 28) | done 2026-12-22: the core's reset at the KO replay's start; FUN_001E6E00's reset of the bone history and kicked petals on +0x87 (a round, the replay's start) and while the replay rewinds (0x8A7ED4); the blossom shower recorded (`yoz_replay`: state, tree, its random state, steps, alpha) and rebuilt from the played record, so a replayed trunk hit sets it off as the fight's did (DOA2U records no shower; its replay lets the last one run on). DOA2U's wall-splat thud bytes (+0x44 / +0x45) are DOA3's splat SE path here | yozakura.c |
| 7 Online | off | |

Still to do:

* **Stage Select name and preview: done** (seen in Sparring's Stage Select). DOA3 rows
  are `{random, id, id, id, u16 name sprite, u16 preview sprite, u16 map x,
  u16 map y, u16 flags}`; sprites are `g_awMenuSpriteRects` 0x3049B8 (0x615
  of 12 bytes: x0, y0, x1, y1, texture slot; slot = 0x5A75A0 + slot * 8,
  `{texture, palette}`). DOA2U's are in its own exe: `g_abStageSelectRows`
  0x6E22A4 (0x18 a row) gives Yozakura name sprite 0x5003F and preview
  0x5000B; `g_apMenuSpriteSets` 0x686698 set 5 is spStgsel.xpr (datahdd.afs),
  so the name is texture 1 (0,126)-(205,140) and the preview texture 4
  (0,64)-(90,128). The port cuts "YOZAKURA" (DOA3's names have no "THE") and
  the preview from the player's disc at boot (doa2u_stage.c), makes two
  textures of its own (texels in the low heap under 64 MB: the D3D library's
  physical mask is 26-bit, so texels in the high heap or the low heap's top
  draw blank) (A8 256x16, A8R8G8B8 128x64) with 8-byte slots of its
  own, and relocates the sprite table (`g_sprite_rects`: every literal
  address into it in the generated code, and rollback_tasks.py's extern) with
  sprites 0x615 (name) and 0x616 (preview).
* **Stage Select flyby: done** (seen in Sparring's Stage Select). DOA3's
  Stage Select shows the stage under the cursor through camera mode 3
  (`ProcessScriptedAnimationCamera` 0x33F20), a script picked from the
  stage's list (0x53110, 0xD2B40, 0xD3230: ids >= 0x32 from
  `g_aStageSelectCameraLists` 0x3EC910, `{u16 ids, count}` per stage, up to
  0x4D; past the table stage 0x58 read garbage and the camera froze).
  DOA2U's menu stage scroll (`StageScrollTask` 0x69E80) runs the same
  system (state 3, 0x4AE50) from its own list (0x63FC90 + stage * 8;
  Yozakura 0x30: script 9, three shots in 30 s). yozakura.c
  `stage_select_flyby` copies script 9 and its four channel scripts
  (look-at, position, roll, field of view: tables at DOA2.xbe 0x62E470 +
  8 * k) from the player's DOA2.xbe, renumbers the opcodes (DOA3 has no
  camera shake 15/16, screen effect 17 (DOA2U fades between the shots) or
  tag 18: they become its no-op 7; DOA3 inserted a vector channel op 7 and
  a scalar one 6), appends them to DOA3's tables (moved: every reader goes
  through the pointers at 0x3DCAFC + 8 * k) and moves the stage list
  (`g_stage_cams`: the generated code's literals) with an entry for 0x58.
* **The bridge** (dat section 6, raised ground at y 4.02): converted, not yet
  handed to the floor code.
* **The two cherry trees: done** as stage props (the shower seen with
  `DOA3_YOZTEST_SHOWER`; the trunks block and take slams by the same code
  as Forest's, not yet seen in a fight). DOA2U's stages declare props through
  an interface (by stage at 0x6E3480; Yozakura's at 0x74EF7C =
  {StageProps_Count2, Yozakura_GetPropCollider, -, Yozakura_OnPropImpact},
  trunks at (-10.8, 6.6) and (7.67, 1.65), radius 0.852, height 9, read
  from DOA2.xbe 0x74EF8C). DOA3 kept the system, but as per-stage switches
  on the stage id (0xC59865), which only Forest's 0x30 trees fill:
  0xE8DC0 count, 0xE8E60 collider (EAX = the output: base x, ground height,
  z, radius x +0x10, height +0x14, radius z +0x18; ECX = the index),
  0xE8F60 inactive, 0xE8FD0 impact (EAX = the prop, ECX = the fighter).
  Their users are the fighter code: 0xDCCA0 (aiming at a prop), 0xDCE30
  (the nearest), 0xDCED0 / 0xDDDF0 (a hit and the push-out: wall type 0x18
  on the prop stages, 0xB elsewhere), 0xA9BD0 (thrown toward a wall), and
  the generic splat path 0xA7990, which calls the impact for the prop index
  at 0x9B2458 (DOA2U's 0xDF38DC). The port overrides the four switches
  (recomp_manual.c -> yozakura.c `yoz_prop_*`) and the two wall-type
  functions for stage 0x58. An impact starts that tree's shower:
  128 blossoms (0x1E5100) in a disc of 3 around the trunk, 3.5 to 5 up,
  drifting with petal group 1 or 2's wind, spinning down (0x1E6B80) and
  settling flat, then fading out at 0.005 a frame; drawn as the kicked-up
  petals are (0x1E52D0: object 0x70). Forest's impact SE (0x4005) is not
  played: DOA2U's Yozakura impact plays none.
* **Reverb rooms: done, DOA2U's** (the log shows room 51 on Yozakura). DOA3
  sets a stage's I3DL2 room (0xE8290; presets at 0x2D3EB8, 0x30 bytes each,
  51 of them) and its slow-motion room (0xE89A0, applied by 0x8ABF0 while
  the game runs slower) from `{room, slow-motion room}` rows by stage bank
  at 0x299AD8, up to 0x4D. Stage 0x58 read past them: {14, 15}, the I3DL2
  Stone Corridor (1.49 s, late reverb -4 mB): far too much reverb on the
  voices. DOA2U's row (0x6E3128 + bank * 8, StageWorkReset 0x14C4A0;
  Yozakura is bank 0x30) names rooms 77 (0.22 s, -927 mB) and 151 (slow
  motion: 5 s, +1400 mB) of its presets (0x6A2558, the same layout).
  yozakura.c `stage_rooms` copies both from the player's DOA2.xbe after
  DOA3's presets (as 51 and 52) and moves both tables (`g_i3dl2_rooms`,
  `g_stage_rooms`: the generated code's literals) with a row for 0x58.
  Since 2026-12-08 the rooms are translated on the way in (d2s.c
  `doa2u_room`, guide 13.4). The host's reverb corrections for DOA3's
  effects image are undone, so room 77 plays at its own 0.22 s and
  -927 mB, no longer stretched to 0.94 s and -307 mB. The room is
  slightly drier than before.
* **Effects not used in fights**: the timed props (0x1E4FC0) run only in
  DOA2U's cutscene 8; the glow's cutscene 0x1A variant.
* **Sound: done, DOA2U's own** (the log's test fights show the bank loaded,
  both loops playing and footsteps by surface; the wall-splat thud not yet
  seen in a fight). Details in
  "Sound" below. BGM is not part of it (DOA3 picks its own track).
* The ZFUNC ALWAYS ground decals (DOA3's render list keeps no depth function).

Testing switches (never set by the game): `DOA3_YOZAKURA_STORY=1` (every Story
fight on Yozakura, a screenshot every 2 s, exits after `DOA3_YOZAKURA_SHOTS`;
logs the first footsteps, the splats and the ambience's state),
`DOA3_AUTOPAD=1` (menu autopilot), `DOA3_YOZTEST_MODE=7` (the autopilot goes
to Sparring's Stage Select instead, puts the cursor on Yozakura, takes
screenshots and exits), `DOA3_YOZTEST_STAGE` (hex: the stage the Story fights
are put on; 0 = the Story's own, for a reference run), `DOA3_YOZTEST_TRACE=n`
(method trace of the n-th fight frame, `Diagnostics\mtrace_manual_*`),
`DOA3_YOZTEST_CAM="ex,ey,ez,tx,ty,tz"` (the frame's view replaced by a
LookAt in world space; the fights seldom look down at the river, e.g.
`-3,2.5,-15,-30,-6,-15`), `DOA3_YOZ_DEBUG` (bits that skip draw parts,
yozakura.c `DBG_*`: 0x2000 no occlusion fades, 0x4000 no kicked-up petals,
0x8000 no river reflection, 0x10000 no ripples, 0x20000 no glow, 0x40000
no falling petals, ...), `DOA3_YOZTEST_SHOWER=1` (a blossom shower every
10 s of fight, the trees in turn; e.g. with the camera
`-4,4.5,-3,-10.8,3,6.6` on tree 0).

### Sound

Every wave is the player's DOA2U disc's: the port ships none.

**The bank.** DOA3 and DOA2U share the `.wva` bank format: `{u32 count,
u32 offsets[count]}` from the bank's start (0 = no wave), each wave a
0x20-byte header (u32 data size, WAVEFORMATEX 0x69 Xbox ADPCM + samples per
block, u32 loop start, u32 loop end; a wave loops when loop start != 0) then
its data. An SE id's high byte picks the bank slot whose key
(`g_anSoundBankKeys` 0x7FE2D4) matches, its low byte the wave; the two
stage slots (5 and 6, data at 0x946320 / 0x97C320, 0x36000 bytes each) are
keyed 0x4000. DOA3 queues a stage's bank from `g_aiStageSoundBankFiles`
0x303B48 (int per stage id, read for 0x32-0x4D only, -1 none; the bank is
loadfile.afs entry value + 0x406, an `env_*.wva`), in
`QueueStageSoundBankLoad` 0x7BF90 and nine more readers (0x7B960-0x7C0A0,
script op 0x811E0); `FileIoRoutine` 0x851A0 loads it with `LoadFile`
0x85C40 (**EAX the file id**, the buffer on the stack) into
`0x2D3E80[4 / 5]`. `FindQueuedAudioBank` 0x86A20 compares the value's low
byte only, so values stay < 0x100.

doa2u_stage.c builds `T:\@2envNC.wva` on first open from datahdd.afs:
DOA2U's `env_NC.wva` (entry 409: 0x4000 and 0x4001 stereo loops, 0x4002 a
mono one-shot) as it is, then the `game_se.wva` (entry 287) waves that
DOA2U plays as footsteps on Yozakura (from DOA2.xbe's table, below) as
0x4003 and up: 20 waves, 210,424 bytes. yozakura.c relocates the table
(`g_stage_envs` / `g_stage_env_last`, the generated code's literals and
bound, and rollback_tasks.py's extern) with stage 0x58 = 27 (0x421, an
unused dmy.bin), and `yoz_load_file` (before LoadFile) turns that load,
into a stage slot's buffer, into the T: name. Without env_NC.wva,
game_se.wva or the footstep table the stage stays silent, as before.

**Ambience and the wall-splat thud: DOA2U's stage SE scripts, ported.**
DOA2U (DOA2.xbe) keeps per stage `g_aStageSEStageRows` 0x7AD248 (12 bytes:
enabled, record range, emitter range), records
`g_aiStageSERecordFirst` 0x7AD138, emitters `g_aiStageSEEmitterFirst`
0x7AD1C0, scripts `g_apStageSEScripts` 0x79A658, emitters
`g_aStageSEEmitters` 0x79AED0 (0x48 bytes: position, working position, SE
id, base volume -100..0, min / max distance, rolloff, attenuation flag,
view-space flag, fade counter, global fade, target and current volume).
`ConfigureStageAmbientSoundScripts` 0x26B040 (from StageWorkReset) ->
`ResetStageSoundScriptRecords` 0x26A840; `TickStageSoundScriptsAndEmitters`
0x26AA10 each unpaused frame runs `ExecuteStageSoundScriptRecord` 0x269EC0
per record (22 opcodes, handlers `g_apfnStageSEOpHandlers` 0x7AD5A0: play,
play if silent, stop, waits, halt, restart, fades, select emitter, set
position / volume, if / else-if / else / end-if on
`CheckStageSECondition` 0x26A600, random variables), then per playing
emitter the fade and the attenuation by the camera's distance
(`f = 1 / ((d - min) * rolloff + 1)` past min, clamped at max). Note
`PlayStageSE` 0x26A7B0 was misnamed: it **stops** (now `StopStageSE`).

Yozakura (0x30): records 247-248, emitters 472-474. Record 247: if the
Xbox outputs surround with Dolby Digital, 472 (the stage, -90) and 473 (the
river, -88) fade in over 15 frames and play if silent; else the same with
the river at -80 (the port is stereo: -80). 473 is attenuated (min 14.76,
rolloff 0.465): the river fades with the camera's distance from it. Record
248: halt; select 474; play (0x4002, min 90); restart.
`Yozakura_PlayWallSplatSE` 0x1E6DA0 moves it to the splatted fighter (bone
0) and triggers it; its trigger is GroundSlamType 3 (Fighter +0x65), set by
DOA2U's AnimDef opcode 0x73, which DOA3's motions lack. 0x1E6E00 stops the
thud on intro / replay start. DOA2U quirk not kept: until record 248 first
runs its emitter is 473, so the first splat moves the river's emitter.

yozakura.c reads the rows, emitters and scripts from DOA2.xbe and runs the
interpreter host-side on Yozakura's live frames (not in the pause), reset on
the first live frame after SetupFloorAndWalls. Voices go through DOA3's
`PlaySoundEffect3DById` 0xA5870 (position for mono waves only, the min
distance through `g_flNextSE3DMinDistance` 0x946300), live volume through
the channel's mB (+0x50, `ConvertLinearVolumeToMillibels` 0xA62C0) and
SetVolume, "playing" through `IsSoundEffectIdPlaying` 0xA63C0, stop
through the channel's DirectSound Stop. The splat trigger is DOA3's own
for its stages' splat SEs (0x107A90, 0x15EA20): a shown fighter's Player
+0x40 (wall splat state) turning 1, unless SEs are off (0x596AA5).

**Footsteps.** DOA2U's `PlayFootstepSE` 0xE5B60 plays
`g_apFootstepSETables` 0x697A40[fighter] -> short[surface * 8 + index]
(every fighter: `g_awFootstepSECommon` 0x697970; type 1 a random index
4-6, a walking step; types 2-9 index type-2), the surface from
`StageSurfaceSE_Yozakura` 0x1E6D30: 2 (the bridge's boards) for
-20 < z < -10, 0 on floor value 8 (the stone paving), 5 (earth) elsewhere.
DOA3's `PlayFootstepSoundEffect` 0x99B30 (ECX fighter, AX type 1-6) uses
`g_apFootstepSoundTables` 0x2DC7A8 (6 a surface; its default row has no
walking steps) and `GetStageSurfaceForSound` 0xE90B0 (0 for 0x58). The
override (`yoz_footstep`) on stage 0x58: DOA3 types 1-4 are DOA2U's
indexes 0-3 (the same ids in both games' tables), type 6 DOA2U's random walking
step, type 5 nothing (as DOA3's default row); DOA2U's floor value
(`doa2u_stage_floor_type`: the converter's copy, the grid holds DOA3's); played like
`PlayCharacterSoundEffect` 0x8EE60 (its guards, `PlayFighterSoundEffectAtBody`
0xA56E0, `RecordReplayFighterSoundEffect` 0x9AE80) but without its voice
cooldown, which DOA2U never applies to footsteps. Body falls are unchanged:
DOA2U's rows 0, 2 and 5 (`g_awBodyFallSECommon` 0x697AB0) equal DOA3's
default row.

### Walls and floor

The two games share the dat's layout but not what its numbers mean, so
the converter (`ground_out`) translates them; the walls' and floor's
behaviour is then DOA3's own code acting on DOA3's values.

**Floor values.** Yozakura's main grid holds 0 (3,285 cells, earth), 8
(2,208, the stone paving around the centre) and 15 (34,509, outside the
walls). DOA2U (`GetFloorTypeAtXZ` 0x1448C0) reads > 14 as outside and
5 / 6 / 7 as stage specials; 0 and 8 are the same ground to it (8 only
picks the footsteps). DOA3 reads bit 3 as outside the ring and bits 0-2 as
a material (`GetFloorMaterialAt` 0xDC6E0: 7 a damage floor), and every
frame tests each bone of a fighter against the floor
(`ProcessFighterWallContacts` 0x93210): a bone over a value >= 8 is a hit
on the nearest wall (`GetFloorMaterialOrBoundary` 0xDC5E0 ->
`QueryNearestWallForBoundary` 0xDC7D0). Kept as they were, the paving
splatted fighters who fell on it in the open, and 15 read as a damage
floor where a bone hung over a wall. The converter takes 8 to 0 and 15 to
DOA3's plain outside 8; DOA2U's values are kept for the footsteps.

**Wall types.** Yozakura's main ground: 16 (7 walls, the plaza's corner
pieces), 18 (64, the fences and buildings), 23 (50, the bridge) and 0xFE
(14, the outer bound); the raised ground (not used) 13 and 14.
* DOA2U: splats on 0x12-0x15, 0x17, 0x18, 0x1A, 0x1B, 0x1F, 0x20, 0x22,
  0x26 (`IsSplatWallType` 0x102430); 16 does not splat (state 2). On
  0x14, 0x15, 0x17, 0x18, 0x1F, 0x20, 0x26 the wall's height counts: its
  vertices' y over the ground (`QueryWallForRange` 0x1473E0, kept per
  fighter in `g_flWallHitHeight` 0xDF3A68). Under 1.2 it is a low wall
  and the splat bends over it (`IsLowWallSplat` 0x1062E0: row 7 of
  `g_awWallSplatMoves` 0x440E88, by `StartWallSplatReactions` 0x107550),
  and moves that need a tall wall skip it (`IsWallTallEnough` 0x106360).
  The bridge's rails stand 1.10 over its deck, its posts 1.8-1.9.
* DOA3's walls have no height: the type says it. `ClassifyWallSplatOnWallHit`
  0xA8EC0 splats on 0xA-0xD, 0x10, 0x11, 0x14, 0x15, 0x18 (8 is a wall
  that does not splat); `IsFullWallSplatType` 0xAB240 gives 0x14 / 0x15
  the low wall's row (0x2D3C80; `g_awWallSplatMoves` 0x2D3C48 holds
  DOA2U's rows 0-10 in order, then DOA3's own). But `StartWallSplatReactions`
  0xA7990 first gives a standing fighter hit within 2.5 of any wall DOA3's
  own close splat (0x2D3CA8), so most hits on a low wall looked like a
  full wall's.
* The port: 16 -> 8, 18 -> 10, and each 23 cut where its height crosses
  1.2 (32 samples along it, DOA2U's SampleHeight) into low parts (0x14)
  and full ones (10): 135 walls become 148. The wall count DOA3 reads is
  the converted dat's. A hand edit in the generated 0xA7990 at 0xA7EA7
  (`yoz_low_wall_splat`) once sent every hit on a 0x14 wall past DOA3's
  close splat, to DOA2U's bend. It was removed on 2026-12-08: by the
  user's decision the rails now behave as DOA3's half-walls (close splat
  first, then the bend over the rail). The trees keep their own reaction
  (`hit_react` 0).

### DOA2U's data: read from the player's DOA2.xbe

Nothing of DOA2U's is shipped. The stage's tables are read at boot from
the imported `HDD\D_2U\DOA2.xbe` (doa2u_xbe.c: size and FNV-1a 64 check,
then by DOA2.xbe virtual address through its section headers): lights, fog,
fighter lights (fights and win poses), the scenery lists, the river's
visibility sphere, petal groups, kick bones, the fade-prop instances and
their lights, the wind block, the reflected objects, the two trunks (yozakura.c
`tables_load`), the ground blocks (replayed from the constant stores of
0x140FA0, doa2u_stage.c `doa2u_stage_ground`) and the Stage Select rows
and sprite sets. Without the file (or with another build of it) the stage
is off.

### Rendering

* **Order.** Opaque objects go through DOA3's 0x17D900 (drawn there and
  then), so the stage is down before the fighters and their shadows, which
  land only where it wrote the stencil. Faded objects go through
  DrawStageObject (0x17DD20) into the frame's last list. The river (0xA8, its
  reflection and the surface 0xAA) comes before the fighters' hair (2026-12-23:
  `d2s_draw_ex`, extra effect 1). The effects (kicked-up and falling petals) are queued into a list
  of their own and run after the frame's lists (0x180730 hook), as DOA2U's
  FlushRenderQueue effect slots run after the fighters.
* **Camera.** The eye, target, view and projection DOA3's camera setter
  (0x29E30) leaves for the frame stand in for DOA2U's camera globals
  (visibility groups, the river's test, fades). DOA3's view is
  x = forward x up (mirrored against a textbook LookAtLH).
* **River reflection** (DOA2U `Yozakura_DrawSurfaceSim` 0x1E69F0 -> 0x278720), ported
  as DOA2U does it through the shared mirror module `d2s_mirror.c` (guide 0.1 / 11.3).
  * It runs before the effects list, while the river shows.
  * DOA2U's block: water object 0xC4, h = -6, clear alpha river * 0.5, flags 0 (no
    fighters), mode 0.
  * yozakura.c `river_reflect`:
    1. `d2s_mirror_begin` clears our 256 x 256 target (alpha = the clear alpha, stencil
       0xFF) and leaves colour writes RGB only, so the alpha stays the water's blend. It
       sets the camera mirrored about y = -6 (DOA2U's LookAt from the mirrored eye, the
       roll negated).
    2. The scene (0x1E4A00): the 23 objects of 0x74EEA8 at stage space * Scale(1, 0.9, 1),
       under the stage's lights, through a render list of its own.
    3. `d2s_mirror_end`.
    4. `d2s_mirror_water` draws 0xC4 at T(0, -6, 0) with DOA2U's water shader (0x7AF0D8 /
       0x7AF0F0, read from the player's DOA2.xbe) and 0x278720's constants:
       * c0-c3 W * V * P, c4-c7 W * V, c8-c18 its vectors;
       * c20-c23 W * V' * P, the target through the mirrored camera.
       Its states: stage 0 the target, stage 1 alpha * its texture, TFACTOR 0x48FFFFFF,
       blend SRCALPHA / INVSRCALPHA, no z writes, alpha GREATER, fog off.
  * The target follows Reflection resolution, as every offscreen buffer.
  * Until 2026-12-08 the river ran on DOA3's water pass 0xE31E0 and DOA3's water shader.
    That shader (0x299F40, 25 instructions) is not DOA2U's (30), and the pass mirrors the
    world under the real view (winding flipped; on Koku An the lit scene came out black).
    The callback overrides 0xEF2A0 / 0xEF2F0 / 0xEF340 are gone.
* **Ripples** (Yozakura_SetupSlotSurfaceSim 0x1E4860,
  ProcessSurfaceSimWaves 0x278000, WriteSurfaceSimNormals 0x2784E0). The
  dat's sections 1-4 hold a hexagonal grid of 2609 nodes, one a vertex of
  the water 0xC4 (count; a lookup grid by x/z; 16-byte cells of 6
  neighbours and a vertex-offset list). Host side, yozakura.c `river_sim`:
  while the river shows, every 5th live frame a random node over the river
  drops to -0.05 (0x1E4950), the heights move as damped waves (0.995, 0.01,
  -0.00005, 0x1E68E0), and each node's unnormalised normal goes into its
  vertex (+0xC), which DOA2U's water shader bends the reflection with.
* **Glow** (effect slot 5, Yozakura_DrawGlow 0x1E6C90: SetStageGlowParams
  {3, 3, 0.1, 0.8} and ApplyStageGlow 0x276830). DOA2U's post-FX: a bright
  pass of the frame into a third-size target (max(0, 2 * (c - 0.1) - 1)),
  a 4-tap blur down into half its height and one across into half its
  width (taps +-1 and +-3 texels, 1/3 and 1/6), added back over the frame
  at TFACTOR 0.8 MODULATE2X. DOA3 has nothing like it and the backend
  cannot run it from the guest side (render targets are substituted only
  on stage 0, without combiners; the frame being drawn cannot be sampled),
  so the host does it (d3d/d3d8_post_glow.c, D3D11, every state put back).
  yozakura.c asks for it after the effects list with NOP marker 0xAE
  (threshold and TFACTOR, 8 bits each), which nv2a_pgraph_d3d11.c runs in
  order with the guest's draws (not in hidden replay frames). The
  intermediate targets are the Xbox's size times Reflection resolution:
  480 x 160, 480 x 80, 240 x 80 (DOA2U's fights draw a 1440 x 480 frame,
  2x supersampled across; STAGE_IMPORT_GUIDE.md, the glow's row).
  Only frames Yozakura was drawn in ask for it (the stage bank keeps the
  id after the fight, through the menus), and the host lets its targets go
  after a frame without it.

## The DOA2U stage

| | |
|---|---|
| STAGE_ID | `STAGE_ID_YOZAKURA` = 0x30 (DOA2.xbe enum) |
| Name string | "THE YOZAKURA" (0x4155CC, name index 2 via 0x9B9E0) |
| Files | `StageFileIDs[0x30]` (0x693C30) = file ids 724 / 725 |
| | `GameFileList` (0x69F120): partition 1 = **datahdd.afs**, entries **186 / 187** |
| | `stage_NC.xpr` 5,386,240 bytes, `sNC_dat.bin` 213,216 bytes, not encrypted |
| Callbacks | `StageDrawFuncTables[0x30]` (base 0x6E2F78) -> 0x748200: Init 0x1E71B0, UpdateAndDraw 0x1E7350, Lifecycle 0x1E5490 |
| Surface SEs | `StageSurfaceSE_Yozakura` 0x1E6D30 (via GetStageSurfaceType) |
| Ambient | `env_NC.wva` (datahdd.afs entry 409, 154,444 bytes, 3 waves); stage SE records 247-248, emitters 472-474 |

The `stage_SA.xpr` / `sSA_dat.bin` in datadvd.afs (and every other datadvd.afs
`stage_*` named like a DOA3 stage) are 8 KB stubs: the real DOA2U stages are
datahdd.afs entries 162-218 (file ids 700-756).

**Import:** the costume import copies datahdd2.afs and datadvd.afs into
`HDD\D_2U`. The stage also needs **datahdd.afs** (267,153,408 bytes) from the
same disc, so the import has to take a third archive.

### Yozakura's own code (DOA2.xbe, 0x1E3BD0-0x1E7350, already named)

* Init (13 functions, 2.7 KB): carves its work areas out of the stage XPR
  buffer (+0x5E0000...+0x5F1000), chain objects (`InitStageChainObjects`,
  table 0x74BA00), **`StageSlot_InitDownsampleTarget({3,3,0.1,1.0,...})`** (the
  glow/bloom target), fighter bone history, falling-petal setup.
* UpdateAndDraw (34 functions, 12.5 KB): visibility fades, fade props,
  floating objects and the river surface sim, trail chain, scenery,
  ground particles, particle pool, cherry blossoms (falling), falling
  particle groups, timed props, lights (`ApplyActiveLight` / `CommitLights`),
  stage SEs, `SetExtraEffectFunc(1, 0x1E6F60)` and `(5, 0x1E6FF0)`, replay and
  online-spectator state sync.
* Lifecycle: msg 1 `Yozakura_LoadSlot`; msg 2 deletes the slot vertex shader
  (0x278700) and `StageSlot_ReleasePostFxShaders`.

Shared engine code it needs, to be found in DOA3 or carried over: the post-FX
targets (`StageSlot_CreatePostFxShaders` 0x273F80, `InitStageDownsampleTarget`
0x274110, `InitStageFullResTarget` 0x274310, `StageSlot_InitDownsampleTarget`
0x276180), `SetExtraEffectFunc` 0x286B40, `DrawStageObjects` 0x2878B0,
`InitStageChainObjects` 0x263EC0, the matrix stack, fog (0x285DC0-0x286160),
`StopStageSE` 0x26A7B0 (formerly misnamed `PlayStageSE`).

## DOA3's side

| | |
|---|---|
| Stage file tables | `g_awStageFileIDsLow` 0x3026E0 (ids < 0x32), `g_awStageFileIDsHigh` 0x3027F8 (ids >= 0x32), 6 bytes each `{tgx, xpr, dat}` (tgx is a 16-byte dmy.bin) |
| Loader | `LoadStageFiles` 0x86120 (AL id, BL slot) -> `FileLoadFunction` xpr into bank `[0][slot*3+0x20]`, dat into `[1][slot*3]`; `ProcessStagePreloadStep` 0x840D0 preloads the next dat (0x48000 bytes max: sNC_dat.bin fits) |
| XPR registration | `RegisterXprResources` 0x86F90 (kind 1 = stage) |
| Per-stage code | **No function table.** If-chains on the stage id: `HandleStageDataLoaded` 0xE8A70 (after load), 0xE8C40 (unload), and more sites still to be listed (update, draw, collision, camera, SE, BGM); stage SE banks by `g_aiStageSoundBankFiles` 0x303B48 (see Sound) |
| Loaded stage per slot | `g_awLoadedStageBySlot` 0x299D48 |
| Stage Select | `g_abStageSelectTable` 0x29C960 (16 bytes a row, +1 stage id, +8 map x), carousel `g_abStageSelectOrder` 0x9B76C4, count 0x29CA5A, Random = row 0x0E |
| File ids with bit 15 | `LoadFile` 0x85C40 opens `T:\<name>` from the name table (16 bytes a name; moved by the recomp to `g_tdata_names`, the last 2048 names DOA2U's) |

DOA3 stage ids in use: 0x34-0x48 (enum `STAGE_ID` in the DOA3 project) plus
0x32/0x33 and 0x49-0x4D. A new id (e.g. 0x4E) needs a row in
`g_awStageFileIDsHigh` (the table is in .data; there is room only if the
entries after 0x4D are unused, else the readers are redirected like the
tdata tables).

## Formats

Both are `XPR0` with an `MDL\0` block, but the object layout differs:

* DOA2U object: `OBJ\0`, 0xA0-byte header, 4 vertex-stream slots at +0x20
  (count, offset, ...), materials tagged 0x80000000 with their size **in
  bytes** at +4 (0xA0), texture stages at +0x70, the draw range
  (stride, slot, start, count, flags) in the record's last 16 bytes.
  This is the layout `parse_doau_xpr` (doa2u_convert.c) already reads.
* DOA3 object: `OBJ\0`, 0x60-byte header (bounding sphere at +0x50),
  materials tagged 0x80000000 with their size **in dwords** at +4, strip
  records (stride, start, count, cull) after the texture stages.
  `build_xpr` in doa2u_convert.c already writes this.

So a stage converter is the costume converter without the skeleton, cloth,
face and weights: re-lay each object, keep the texture data block as is.

`sNC_dat.bin` has 6 sections (`0x18, 0x14CA0, 0x14CA4, 0x1BE64, 0x26184,
0x2F348`) where DOA3's have 3 (`sHON_dat.bin`: `0x0C, 0x126C0, 0x31298`;
some DOA3 stages wrap theirs in an `LNK\0` container). The first section of
both is the same kind of grid (0xF000 / 0x8000 fill words). What each
section is still has to be read from 2U's `InitStageCollisionData` 0x144F70 /
`GetStageData` 0x2650B0 and their DOA3 counterparts.

## Plan

1. **Dip switch** "DOA2U Yozakura in the stage list" (off by default; fixed
   off in netplay: `k_netplay` 0).
2. **Import**: take datahdd.afs too (size + FNV-1a 64 check like the other
   two), into `HDD\D_2U`.
3. **Files**: two names in `g_tdata_names` (`@2stgNC.xpr`, `@2sNC_dat.bin`)
   served by the memory-file provider, converted on first open; the stage's
   file table row is `{0xFFFF, 0x8000|xpr, 0x8000|dat}`.
4. **Stage id and select entry**: new id, file table row, a Stage Select
   row (name, preview, world map place), random-stage tables, BGM.
5. **Converter**: stage XPR (objects) and dat.bin (collision, walls, ring,
   camera, lights, fog).
6. **Stage code**: Yozakura's Init / UpdateAndDraw / Lifecycle and the
   surface SEs, hooked into DOA3's per-stage if-chains with recomp
   overrides; the DOA2U engine pieces DOA3 lacks (post-FX glow, extra
   effect callbacks) carried over with them.
7. Online: not offered (the dip switch is off in netplay sessions).

## Offscreen buffers and bloom (2026-12-23)

The rule for every stage is STAGE_IMPORT_GUIDE.md section 29. On this stage:

* **Offscreen buffers** (Xbox size x Reflection resolution):
  * The river's mirror target, 256 x 256 (`d2s_mirror_create(.., 8, 8)`).
* **Bloom**: DOA2U's {div 3, threshold 0.1, TFACTOR 0.8}, slot 5 (0x1E6C90). Ported.
