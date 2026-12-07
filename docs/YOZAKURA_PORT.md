# Yozakura (DOA2 Ultimate) as a DOA3 stage: research notes and plan

Every address below has also been written to the Ghidra projects (names and
plate comments) so the two stay in step.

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
| 6 Stage code | partly: ground, lights, fighter lights, fog, scenery with visibility fades, fade props (lit), wind, falling and kicked-up petals (own render list), the river (surface, UV scroll, floating petals, reflection, ripples), glow, the cherry trees as stage props (blossom shower) | yozakura.c, recomp_manual.c overrides |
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
* **Effects not used in fights**: the timed props (0x1E4FC0) run only in
  DOA2U's cutscene 8; the glow's cutscene 0x1A variant.
* **Sound**: stage SEs, surface SEs (footsteps, `StageSurfaceSE_Yozakura`),
  the wall-splat SE 0xF8 at the fighter (0x1E6DA0, keyed on the splat flag
  0xDF3A78 that ProcessWallSplatAndSlamEffects sets), ambient (`env_NC`?),
  BGM.
* The ZFUNC ALWAYS ground decals (DOA3's render list keeps no depth function).

Testing switches (never set by the game): `DOA3_YOZAKURA_STORY=1` (every Story
fight on Yozakura, a screenshot every 2 s, exits after `DOA3_YOZAKURA_SHOTS`),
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
  DrawStageObject (0x17DD20) into the frame's last list. The effects (the
  river surface 0xAA, kicked-up and falling petals) are queued into a list
  of their own and run after the frame's lists (0x180730 hook), as DOA2U's
  FlushRenderQueue effect slots run after the fighters.
* **Camera.** The eye, target, view and projection DOA3's camera setter
  (0x29E30) leaves for the frame stand in for DOA2U's camera globals
  (visibility groups, the river's test, fades). DOA3's view is
  x = forward x up (mirrored against a textbook LookAtLH).
* **River reflection** (DOA2U `Yozakura_DrawSurfaceSim` 0x1E69F0 ->
  0x278720). Runs on DOA3's own water-reflection pass 0xE31E0: before the
  effects list, while the river shows, its block (0x9BB410 + slot * 0x40) is
  filled for the call (h = -6, clear alpha = river * 0.5, water object 0xC4,
  mode 0) and restored after. Its three callbacks are DOA3's 0xEF2A0 /
  0xEF2F0 / 0xEF340 (overrides that run Yozakura's while it runs): the 23
  objects of 0x74EEA8 at stage space * Scale(1, 0.9, 1) under the stage
  lights, into a 256x256 A8R8G8B8 target of the port's own (header and
  texels allocated at boot, LIN_D24S8 depth via XGSetSurfaceHeader), then
  the target on stage 0 for the water. The water is drawn with DOA3's water
  shader (declaration 0x299F28 / program 0x299F40, the same as DOA2U's
  0x7AF0D8 / 0x7AF0F0), created once. DOA3 mirrors the view
  (view * T(0, h) * S(1, -1, 1) * T(0, -h)) where DOA2U mirrors the eye, so
  the winding flips: NV2A's front face (method 0x3A0) is flipped for the
  mirrored objects without touching D3D's FRONTFACE cache, which
  SetRenderState_CullMode reads to pick the face to cull. DOA2U reflects
  no fighters (its flags 0); mode 0 draws them, so their IsVisible bytes
  (0x59CF58 + i * 0x68 + 0x52, checked by 0x49BA0) are cleared for the call.
* **Ripples** (Yozakura_SetupSlotSurfaceSim 0x1E4860,
  ProcessSurfaceSimWaves 0x278000, WriteSurfaceSimNormals 0x2784E0). The
  dat's sections 1-4 hold a hexagonal grid of 2609 nodes, one a vertex of
  the water 0xC4 (count; a lookup grid by x/z; 16-byte cells of 6
  neighbours and a vertex-offset list). Host side, yozakura.c `river_sim`:
  while the river shows, every 5th live frame a random node over the river
  drops to -0.05 (0x1E4950), the heights move as damped waves (0.995, 0.01,
  -0.00005, 0x1E68E0), and each node's unnormalised normal goes into its
  vertex (+0xC), which DOA3's water shader bends the reflection with.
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
  intermediate targets keep 160 / 80 lines whatever the host resolution.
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
| Ambient | `env_NC`? (datahdd.afs `env_*.wva` entries 395-420; NC's not yet matched) |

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
`PlayStageSE` 0x26A7B0.

## DOA3's side

| | |
|---|---|
| Stage file tables | `g_awStageFileIDsLow` 0x3026E0 (ids < 0x32), `g_awStageFileIDsHigh` 0x3027F8 (ids >= 0x32), 6 bytes each `{tgx, xpr, dat}` (tgx is a 16-byte dmy.bin) |
| Loader | `LoadStageFiles` 0x86120 (AL id, BL slot) -> `FileLoadFunction` xpr into bank `[0][slot*3+0x20]`, dat into `[1][slot*3]`; `ProcessStagePreloadStep` 0x840D0 preloads the next dat (0x48000 bytes max: sNC_dat.bin fits) |
| XPR registration | `RegisterXprResources` 0x86F90 (kind 1 = stage) |
| Per-stage code | **No function table.** If-chains on the stage id: `HandleStageDataLoaded` 0xE8A70 (after load), 0xE8C40 (unload), and more sites still to be listed (update, draw, collision, camera, SE, BGM) |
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
