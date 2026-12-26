# Importing a DOA2 Ultimate stage into DOA3: the complete guide

This guide covers everything needed to bring another DOA2U stage into DOA3 the way
Yozakura was brought in (rollback.480). It is written from that port. Every address
it gives is DOA3.1's (`Default.xbe`) or DOA2U's (`DOA2.xbe`), as named in the two
Ghidra projects. Each one says which game it belongs to.

Read with it:

* [YOZAKURA_PORT.md](YOZAKURA_PORT.md): the worked example, with its research notes and its Status table.
* `doa3/src/game/doa2u_stage.c` / `.h`: the host side (archives, converters, the memory-file provider).
* `doa3/src/game/recomp/yozakura.c` / `.h`: the guest side (tables, hooks, the stage's ported code).
* `doa3/src/game/recomp/recomp_manual.c`: the overrides that call into yozakura.c (search for `yoz_`).

The guide uses these terms:

* **guest**: the recompiled Xbox code and its memory.
* **host**: our own C code.
* **gen**: the recompiler's output in `src/game/recomp/gen/`.
* **override**: a function listed in `tools/recomp/overrides_3.1.txt`, whose generated body is renamed `sub_X_gen` so that a hand-written `sub_X` replaces it.

---

## 0. Ground rules

1. **Ship nothing of DOA2U's.** Every byte of the stage comes from the player's own disc,
   through the DOA2U import into `HDD\D_2U`:
   * `datadvd.afs` and `datahdd2.afs` come from the costume import.
   * `datahdd.afs` and `DOA2.xbe` come from the stage import.

   Tables are read from the player's `DOA2.xbe` at boot (`doa2u_xbe.c`). Never paste
   DOA2U data into the source. That includes light values, wall lists and sound scripts.
   If the file is missing or is another build (size and FNV-1a 64 check), the stage is off.
2. **Use DOA2U's own data and code, translated.** Do not hand-make substitutes. Where the
   two games' numbers mean different things (wall types, floor values, script opcodes), the
   converter translates them. Check how DOA3 reads every value you pass through.
3. **Offline only**, until someone does the netplay work (section 15). The stage hides
   behind a dip switch that is fixed off in netplay.
4. **Implement every stage-specific effect.** A port is finished only when the stage does
   in DOA3 everything it does in a DOA2U fight. That covers:
   * every function its Init, UpdateAndDraw and Lifecycle reach;
   * its props, its stage SEs and ambience, and its footstep surfaces;
   * its wall and floor behaviour;
   * its lights, fog, reflections, particles and post effects.

   An effect is never dropped because DOA3 lacks the engine piece behind it. Carry the
   piece over, or do it host-side, as was done for Yozakura's glow
   (`d3d/d3d8_post_glow.c`). Only effects that DOA2U runs outside fights (cutscenes) may be
   left out. List each of those in the port document with its address and the reason.
   Section 11.1 explains how to build the list of effects, and the port document's
   Status table tracks each one until it is done.
5. **Report every finding back to both Ghidra projects** as you go, not at the end. That
   means names, plates and typed globals, then `save_all_programs`, for:
   * each DOA2U function and table you read;
   * each DOA3 function you hook, override or edit, and each table you relocate;
   * each place where the two games differ.

   A finding that exists only in our code or our docs has not been reported. See section 19.
6. **Keep a port document with a Status table**, as YOZAKURA_PORT.md does. A stale status
   line misled a later session once.
7. **Danger zones must work correctly.** A danger zone is anything at the stage's edges
   or surfaces that hurts, stops or redirects a fighter:
   * explosive or electrified walls and floors;
   * damage floors and water;
   * low walls that fighters go over, and ledges or floors they fall through;
   * the extra boundaries that DOA2U keeps outside the dat (section 8.6).

   Each one has to behave as it does in DOA2U: the same trigger, the same damage, the
   same reaction move, the same sound and effect, and the same camera. It must also give
   the same result in replays. Wall and floor *types* are not enough, because a lot of
   this is per-stage code in both games. List every danger zone in the effect inventory
   (11.1), port it, and check each one by hand against DOA2U before marking it done.
8. **The stage must be selectable everywhere a DOA3 stage is** (section 10):
   * **Stage Select**: it appears correctly, with its row, name, preview, flyby camera
     and cursor position, in every mode that offers the screen. A stage belongs to the
     single fights' list, the Tag list or both, by its category. DOA3 keeps them apart
     (Tag's list starts at row 9).
   * **The Stage Select scroll** (the flyby reel under the cursor) is correct and matches
     DOA2U's menu stage scroll: the same camera scripts and timing, and the stage drawn as
     DOA2U draws it there. For example, transparent objects don't fade in or out during
     the reel. The stage's effects run in the reel exactly when DOA2U runs them in its
     scroll, and nothing pops, flickers or shows half-loaded (10.4).
   * **Random on Stage Select**: Random can land on it, in the list(s) it belongs to (Tag
     or singles), as often as on any DOA3 stage of that list.
   * **Modes where the player doesn't choose the stage** (Arcade / Story, Survival, Time
     Attack, Team, Watch, CPU fights and any other automatic pick): the stage is in the
     pool those modes draw from, by the same category rule.

   A stage that only shows up on Stage Select is not finished. Check each pick path in a
   scripted run (the log names the stage loaded) and by hand. Record the result for each
   mode in the port document.
9. **Transparencies must render correctly.** Every translucent or alpha-tested part of
   the stage looks as it does in DOA2U: foliage and fences cut out cleanly, glass, water,
   smoke, fades and glows blend with what is behind them, nothing drops out or shows
   black or opaque, and nothing sorts wrongly against the fighters or the rest of the
   stage. That means DOA2U's blend, alpha-test and z-write states, its draw order, and
   the right list (11.3). Compare from the same camera against DOA2U, at both fighters'
   positions and through the Stage Select flyby, where they must also not fade as they
   don't in DOA2U's scroll (rule 8). Do the same with the Reflection resolution and other
   host settings changed.
10. **The stage reflects its state correctly in replays.** While the game plays a replay
    (the after-round replay and any other replay DOA3 has), the stage shows at every frame
    the state it had at that moment of the fight, not its state at the end of the round:
    * **breakables and props**: doors, panels, the snowman and the like are whole before
      the replayed hit breaks them, break at the same frame, and their pieces fly the same
      way;
    * **areas and transitions**: the replay starts in the area the replayed part began in.
      A fall to another area (Koku An's courtyard) happens in the replay when it happened
      in the fight, with the same ground, walls, camera shots and the other fighter's jump;
    * **surface state**: footprints, snow deformation, ripples, splashes and spray build up
      as they did, from the replay's start;
    * **stage sounds and ambience** follow the replayed frames;
    * **anything that feeds the fight** (walls, floor, props, boundaries) gives the same
      result, so the replayed fighters do what they did.

    When the replay ends, the stage returns to the state the game needs next: the next
    round's reset, or the end of the fight. Stage state kept host-side (our own C
    statics) is the usual trap, because the guest's replay code can't rewind it. Hook the
    replay's start, seek and end, and restore or recompute that state from the guest's,
    or record it per frame. Test with a round that breaks something and changes area,
    then watch the whole replay. Also check the camera's replay shots against the stage's
    ground and walls.

### 0.1 Design decisions (the user's, 2026-12-08)

These override rule 2 where they apply. Follow them in every port unless the user says
otherwise.

* **Half-walls behave as DOA3's.** The first hit into a low wall gives DOA3's close splat
  (the slow slump, 0x2D3CA8). The second gives the half-wall fall reaction (the bend over
  the wall, row 7, 0x2D3C80). DOA2U's own rule, where every hit on a 0x14 wall goes
  straight to row 7, is not ported. The old hand edit at 0xA7EA7 is removed (8.5).
* **A prop may take a DOA3 stage's prop reaction** when it suits the prop better than
  DOA2U's. Koku An's snowman takes Lost World's (`D2SProps.hit_react`, section 12).
* **DOA2U's move-dependent boundaries become DOA3's** (8.6, branch 4). These are the roof
  beams and eaves that stop a throw or hold carried up high (wall type 0x11, sets picked
  by `GetBoundaryMoveRequirementMatch` 0x10B960). DOA3 has the same rule: 0xAA8C0's stage
  cases (Ice Cave, Tao, Azuchi's room, ...) test DOA3's airborne-throw lists, then the
  same kind of polyline sets. So the stage's sets are copied from DOA2.xbe and handed to
  DOA3's rule (`d2s_move_bounds`, rollback.484), with DOA3's move lists in place of
  DOA2U's. (Until 2026-12-08 they were left out; the user found the interior's beams
  missing.)
* **Floor behaviour follows DOA2U's values, not their names.** A DOA2U value that DOA2U
  treats as slippery (5, 6, 9) maps to DOA3's slippery material 6, whatever DOA3 calls it
  (8.3).
* **Every other DOA2U interaction rule is ported.** Survey them as 11.1 describes, port
  them through the shared core (`d2s_*`), and keep the ones only one stage has in that
  stage's own file.
* **A 2U stage's reflections use DOA2U's reflection method**, not DOA3's, and follow the
  Reflection resolution setting. Run them through the shared mirror module
  (`d2s_mirror.c`, 11.3). DOA3's water pass 0xE31E0 is not used for imported stages.
* **Every offscreen buffer and screen pass follows the Reflection resolution setting**, and
  the bloom has a dip switch (the user, 2026-12-23; section 29).
* **Effects are preserved 1:1 with DOA2U.** Every stage effect looks and behaves as it
  does in DOA2U: the same objects, timing, colours, blend modes, opacity, constants and
  shaders (read from the player's DOA2.xbe). Port DOA2U's values as they are; don't
  approximate them, tune them by eye, or swap in a DOA3 look-alike. If the result on
  screen differs from DOA2U's, the fault is in the port or the host. Find it and fix it
  there; don't change the effect's values to compensate. Koku An's floor reflection is
  the example: it drew at nearly full strength because the host ignored TFACTOR (11.3).
  The fix went into the host; DOA2U's 0.275 stayed. The only exceptions are the
  decisions in this section.
* **Gameplay defers to DOA3 (the user's rule, 2026-12-08):** "cliff fall throws should be
  doa3's. anything gameplay related should defer to doa3 unless there's no equivalent
  available." So:
  * where DOA3 has an equivalent mechanism, DOA3's behaviour wins: fall damage, slip
    floors, splat and slam reactions, danger damage, stage-fall throws;
  * DOA2U's cliff / ledge edge 0x21 becomes DOA3's stage-fall-throw edge (wall 8 with an
    edit at 0xA96A0, or DOA3's real equivalent once found); the throws are DOA3's own and
    DOA2U's `HandleStageFallThrowMoves` is not ported;
  * the next round starts as DOA3's do (0x76DD0 resets to the top tier); DOA2U's
    "stay where the last round ended" is not ported and there is no hook for it;
  * DOA2U's behaviour is ported only where DOA3 has none (the stair transition and its
    tumble, 23.5; Downtown's breakable floor panels, ...);
  * the stage's data (grounds, walls, boundaries, transitions) is still DOA2U's, fed
    into DOA3's mechanisms, and visual and audio effects are still DOA2U's own.
  This narrows "every other DOA2U interaction rule is ported" above to rules DOA3 lacks.

### 0.2 Coordinator decisions (the user may revise)

Taken in the shared-core pass of 2026-12-08 (rollback.486); the user may change any of
them.

* **Danger damage: DOA3's level.** DOA3's danger damage table 0x2D3B60 is indexed by
  0x5A27FC (set to 2 at 0x87770); row 2 is {0.1601, 4, 10, 10}, exactly DOA2U's
  0x6A8020-0x6A802C, so the default gives DOA2U's damage anyway. The imported stages use
  DOA3's level and table as they are (the user's rule above settles it).
  CYCLOTRON_PORT.md's "DOA3 doubles it" is wrong; DANGERZONE_PORT.md is right.
* **Danger-KO flag 0x87D22C = DOA3's 0x5A25DC** (section 27.3): set it to 2 wherever
  DOA2U's stage code sets 0x87D22C = 2.
* **Danger walls by DOA2U's group.** An imported stage keeps a slam into a wall
  (GroundSlamType 2) when DOA2U's 0x101B10 puts it in the danger group (2, 9, 0xD, 0x14,
  0x18, 0x1F, 0x21, 0x25, 0x29, 0x2A, 0x31, 0x33, 0x38; 5 in area 1): `d2s_danger_stage`,
  through DOA3's own danger case at 0xA8B67 (a gen hand edit in 0xA8B10). DOA3 then
  keeps the slam only next to a 0xC / 0xD / 0x18 wall (0xAA440) and not on a prop, so
  the stage's danger walls must map to 0xC (or 0xD / 0x18).
* **Over-the-wall falls by DOA2U's group.** 0xABAE0 approves an imported stage when
  DOA2U's `IsStageFallOverWallAllowed` 0x101B80 would (1, 8, 0xC, 0xF, 0x10, 0x15, 0x1A,
  0x22, 0x23, 0x28, 0x29; 0x39 in area 0): `d2s_fall_over_stage`. Koku An keeps its own
  rule (kokuan.c).
* **rollback.495: the over-the-wall fall itself, on those stages.** Approval alone gives
  state 4. DOA3's StartWallSplatReactions 0xA7990 then has no case for an imported stage,
  so state 4 turned back into a plain splat. Now `d2s_fall_reaction_row` runs 0xA7990 as
  Lorelei's, with DOA2U's splat row for the stage in row 1's place (0x107550: row 2; Opera
  and Demon's Church's upper row 1). `d2s_fall_kept` applies 0x107B60's keep rule in the
  0xA8B10 hand edit. Both are in d2s.c, and Koku An keeps its own copies. Aerial Gardens'
  railing was the first stage tested with them (AERIALGARDENS_PORT.md, Status).
* **The heavy landing after a fall through a wall (2026-12-20).** Lorelei's branch of
  0xA7990 sets 0x9B2730 (DOA2U 0xDF3C60: the fall's move is chosen) on every row, so
  BeginAirborneStageFall 0xA92C0 kept the splat move and gave no stage-fall reaction.
  Row 2's knock (0x41AC / 0x41AD / 0x4196 / 0x4197) lands like an ordinary knockdown
  (0x4215, 17 frames). DOA2U's 0x107550 sets the flag only on rows 1 and 8, so on row 2
  the fighter still gets the fall reaction over the danger floor (DOA3 0x423E..0x4241),
  and that lands in the heavy slam (0x4242..0x4245, about 50 frames). The 0xA7990
  override (recomp_manual.c `a7990_row`) clears the flags its call set when the row is
  2, for Koku An and every stage `d2s_fall_reaction_row` sends to row 2. Measured on
  Koku An's panel 0. DOA2U's other use of the flag, `ResolveEndStateMove` 0x10EFF0, turns
  a fall reaction's heavy landing back into the ordinary one when no stage fall followed;
  DOA3 has no such remap, and it is not ported.
* **Miyama: one id (dark).** The seasons (0x3F spring, 0x40 fall, 0x41 winter) are not
  registered; MIYAMA_PORT.md has the variant design for later.

### 0.3 Shared math helpers (`recomp/d2s_math.h`)

DOA2U's stage code calls the same Core::Math helpers everywhere. Each port used to
carry its own copy (m_ident in 9 files, rndf in 10, cross3 / dot3 / dist3 in 6-7, ...).
New code includes `d2s_math.h` and uses its versions instead:

* scalars: `d2s_rndf` (Random / 32768 on the shared stream), `d2s_atan16`
  (FixedAtan2), `d2s_acos16` (0x283650), `d2s_deg16`, `d2s_clampf(v, lo, hi)`;
* 3-vectors: `d2s_v3_sub / _dot / _cross / _len / _dist / _norm` (Normalize) and
  `_unit` (0x2838A0), `d2s_plane3` (0x14BB90), `d2s_plane_line` (0x14A9F0);
* matrices (row vectors, as DOA2U's): `d2s_m_ident / _mul / _point` (TransformPoint)
  `/ _dir` (TransformDir4) `/ _project / _inverse` (0x284E10), `d2s_w_rh`
  (MultiplyWorkMatrixRH), `d2s_m_billboard` (the yaw / -pitch sprite matrix).

They are static inline with a `d2s_` prefix, so they cannot clash with the older local
copies. Move a file's copies over when you next work on that file, checking that the
local version has the same meaning (Island's `clampf(v, hi)` clamps to [0, hi],
Yozakura's to [-lim, lim]; Rayhouse and Yozakura keep their own random streams on
purpose). A helper two stages need goes into the header, not into a third copy.

---

## 1. The pipeline at a glance

```
 player's disc ──import──> HDD\D_2U\{datadvd,datahdd,datahdd2}.afs, DOA2.xbe
                                    │
   doa2u_stage.c (host)             │  find the entries by name, read, convert on first open
   ├─ XPR converter  stage_XX.xpr ──┼─> T:\@2stgXX.xpr     (DOA3 object layout)
   ├─ dat converter  sXX_dat.bin ───┼─> T:\@2sXX_dat.bin   (LNK, DOA3 wall/floor values)
   ├─ SE bank        env_XX.wva + game_se.wva ─> T:\@2envXX.wva
   └─ Stage Select art (spStgsel.xpr) -> linear images
                                    │  memory-file provider (xbox_vfile_set_provider)
   yozakura.c (guest side)          ▼
   ├─ boot: T: names, file table row, relocated tables (select rows, sprites,
   │        flyby cams, reverb rooms, I3DL2 presets, sound banks), DOA2U tables
   ├─ load: HandleStageDataLoaded 0xE8A70, SetupFloorAndWalls 0xDBA40
   ├─ frame: DrawCurrentStage 0xE8590 (the stage's ported UpdateAndDraw),
   │         lights 0xBC530 / fog 0xBD830 / fighter lights 0xBC680,
   │         effects list after 0x180730, reflections (d2s_mirror.c)
   ├─ sound: LoadFile 0x85C40 (bank), PlayFootstepSE 0x99B30, SE scripts host-side
   ├─ props: 0xE8DC0 / 0xE8E60 / 0xE8FD0, 0xDCED0 / 0xDDDF0
   └─ walls: converted types + gen hand edits in 0xA7990 / 0xA8B10 / 0xABA50 (d2s_secondary,
             d2s_prop_reaction) and the stage's own (Koku An: 0xA77B0, 0xA96A0)
```

DOA3 has **no per-stage function table**. Its stage code is a set of if-chains and
`switch`es on the stage id, and its per-stage data tables end at id 0x4D. So a new stage
id needs two things. Each per-stage switch it should take part in is overridden. Each
per-stage table it must have a row in is relocated or bypassed.

---

## 2. Before you start

### 2.1 Tools and data

* **Build** (PowerShell):
  `& "C:/Program Files/CMake/bin/cmake.exe" --build C:/Users/franc/doa3-recomp/doa3/build --config Release`
* **Test data**: the DOA2U archives and `DOA2.xbe` are in `C:/Users/franc/DOA2U-Recomp/doa2u/game/DOA2`.
  There is also a DOA2U recomp project there, with named stage functions in `analysis/ghidra_names.json`.
* **Ghidra over HTTP** at `127.0.0.1:8089`, with `program=DOA2.xbe` or `program=Default.xbe`.
  * Reading: `decompile_function?address=`, `get_function_by_address`, `get_xrefs_to`.
  * Writing: `rename_function_by_address`, `set_plate_comment`, `rename_or_label`, `set_global`, `save_all_programs`.
  * The server enforces Hungarian naming: `g_` globals, a type prefix on typed arrays (`g_fl...` for float arrays), and so on.
* **A quick AFS/XBE reader in Python** saves a lot of time. You need to list an archive's
  name table, read an entry and read `DOA2.xbe` by virtual address. The name table sits
  after the entry table, at `{u32 offset, u32 size}`; when that is 0 it sits at
  `[first entry offset - 8]`. Each name record is 0x30 bytes.

### 2.2 How the game is tested

* The user tests by hand through the menus. Scripted runs are for you.
* Logging: `DOA3_SINGLE_WINDOW=0` and `Logging=1` capture stderr. All the port's
  messages start with a tag (`[YOZAKURA]`, `[YOZTEST]`). Give a new stage its own tag.
* Scripted fight on the stage, from `doa3/build/release`:
  `DOA3_AUTOPAD=1 DOA3_SINGLE_WINDOW=0 DOA3_YOZAKURA_STORY=1 DOA3_YOZAKURA_SHOTS=4 timeout 220 ./DOA3.exe > log 2>&1`
  The autopilot walks into Story mode and puts every fight on the stage. It takes a
  screenshot every 2 s while the stage is drawn and exits after N shots.
* Other switches are listed in YOZAKURA_PORT.md "Testing switches": `DOA3_YOZTEST_MODE=7`
  (Stage Select; `DOA3_YOZTEST_LIST=1` puts the test stage on the lists for the run when it
  is kept off them), `DOA3_YOZTEST_CAM` (a fixed camera, on every stage; `head,dist,yaw,dy` or
  `head2,...` frames P1's or P2's head), `DOA3_YOZTEST_OPP=n` (the Story opponents: 20 is
  Christie, whose soft hair shows draw-order faults), `DOA3_YOZTEST_STAGE2` (hex: every second
  fight there), `DOA3_YOZTEST_STATES=1` (26.7b), `DOA3_YOZ_DEBUG` (bits that skip
  draw parts), `DOA3_YOZTEST_TRACE`, `DOA3_YOZTEST_SHOWER`. Generalise them or add your own.

---

## 3. Choosing the stage

### 3.1 Where DOA2U keeps a stage

| What | DOA2.xbe |
|---|---|
| Stage ids | enum `STAGE_ID` (Yozakura 0x30) |
| Files | `StageFileIDs` 0x693C30: `{u16 xpr, u16 dat}` per stage id (file ids) |
| File id -> archive | `GameFileList` 0x69F120: u32 per file id = `u8 partition, u8 0, u16 entry`. Partition 0 is **datadvd.afs**, 1 is **datahdd.afs**, 2 is datahdd2.afs |
| Ground setup | `SetupFloorAndWalls` 0x143B10: a switch on the stage id (and `SubStageID` / `TransitionID`) that calls one setup function per area (Yozakura: `SetupGround_Yozakura` 0x140FA0) |
| Stage code | `StageDrawFuncTables` (base 0x6E2F78) per stage: `{Init, UpdateAndDraw, Lifecycle}` |
| Props | prop interface by stage at **0x6E3360** + id * 4 (Yozakura's 0x74EF7C = `{count, GetPropCollider, -, OnPropImpact}`; 0x6E3480, with the same layout, is a second prop system, the throw-into props of DEMONSCHURCH_PORT.md, 23.6). Of the shared-core pass's nine stages only Island (0x6ED610) and Downtown (0x6F91C8) have one at 0x6E3360; the earlier "none" claims were read at 0x6E3480 (which is 0 for all nine) |
| Lights / fog / fighter lights | 0x6C9BF8 + id * 0x140, 0x6C9318 + id * 0x20, fights 0x6CF4B8 + id * 0x140, win poses 0x6D4D78 + id * 0x140 |
| Reverb rooms | 0x6E3128 + bank * 8 `{room, slow-motion room}`, presets at 0x6A2558 (0x30 bytes each) |
| Stage SE scripts | rows `g_aStageSEStageRows` 0x7AD248 (12 bytes per stage) -> records 0x7AD138, emitters 0x7AD1C0, scripts 0x79A658, emitters 0x79AED0 |
| Footsteps | `g_apFootstepSETables` 0x697A40, surface from `GetStageSurfaceType` -> `StageSurfaceSE_<stage>` (Yozakura 0x1E6D30) |
| Stage Select | rows `g_abStageSelectRows` 0x6E22A4 (21 rows and Random, 0x18 bytes each, the span table {0,16} / {16,5} / {0,21} in row 0's first bytes: singles rows 0-20, Tag rows 16-20 = ids 0x09, 0x38, 0x37, 0x33, 0x36; +0xD stage id, +0x10 name sprite, +0x14 preview sprite); sprite sets `g_apMenuSpriteSets` 0x686698 (set 5 = spStgsel.xpr, datahdd.afs) |
| Stage Select flyby | 0x63FC90 + stage * 8 (script ids); camera channel tables at 0x62E470 + 8 * k |

**Watch out:** datadvd.afs also holds `stage_*` entries named like **DOA3** stages
(`stage_SA.xpr`, ...). Those are 8 KB stubs. The real DOA2U stages are the entries that
`GameFileList` names.

### 3.2 The arena stages

The xpr/dat entries below are listed by `GameFileList`. Areas counts the ground setup
functions that `SetupFloorAndWalls` picks for the stage. A stage with more than one area
has sub-areas or transitions, which are far more work: see 3.3.

| Id | Stage | Archive | xpr / dat entries | Files | Areas |
|---|---|---|---|---|---|
| 0x00 | White Storm (upper) | datahdd | 162 / 163 | GL1 | 2 (`SubStageID`) |
| 0x03 | White Storm (lower) | datadvd | 208 / 209 | GL2 | 1 |
| 0x01 | Aerial Gardens night (top) | datadvd | 216 / 217 | AG1N | 2 |
| 0x1A | Aerial Gardens night (lower) | datadvd | 218 / 219 | AG2N | 3 |
| 0x0F | Aerial Gardens day (upper) | datahdd | 170 / 171 | AG1D | 2 |
| 0x10 | Aerial Gardens day (lower) | datahdd | 215 / 216 | AG2 | 3 |
| 0x08 | Crimson (top) | datahdd | 176 / 177 | KL1 | 3 |
| 0x21 | Crimson (lower) | datahdd | 217 / 218 | KL2 | 2 |
| 0x09 | Danger Zone | datahdd | 164 / 165 | DS1 | 1 |
| 0x0A | Burning Opera | datahdd | 166 / 167 | OH | 4 |
| 0x0B | Opera | datadvd | 214 / 215 | OH2 | 4 |
| 0x0C | Demon's Church (upper) | datahdd | 168 / 169 | SN | 1 |
| 0x0D | Demon's Church (lower) | datadvd | 210 / 211 | SN2 | 1 |
| 0x12 | Miyama (dark) | datahdd | 207 / 208 | MI | 1 (shared) |
| 0x3F | Miyama (spring) | datahdd | 211 / 212 | MISM | 1 (shared) |
| 0x40 | Miyama (fall) | datahdd | 209 / 210 | MIAU | 1 (shared) |
| 0x41 | Miyama (winter) | datahdd | 213 / 214 | MIWI | 1 (shared) |
| 0x13 | Koku An | datahdd | 178 / 179 | NK | 2 |
| 0x15 | Dragon Hill (upper) | datahdd | 172 / 173 | PO | 7 (`TransitionID`) |
| 0x1E | Dragon Hill (lower) | datadvd | 212 / 213 | PO2 | 1 |
| 0x18 | Biolab | datahdd | 174 / 175 | BL | 1 |
| 0x1F | Prairie | datahdd | 182 / 183 | PR | 6 |
| 0x29 | Burai Zenin | datahdd | 180 / 181 | TE | 1 |
| 0x30 | **Yozakura (done)** | datahdd | 186 / 187 | NC | 1 |
| 0x31 | Island | datahdd | 190 / 191 | BC | 1 |
| 0x32 | Shrine | datahdd | 192 / 193 | FC | 3 |
| 0x33 | Ray House | datahdd | 188 / 189 | LT | 1 |
| 0x34 | Safari | datahdd | 196 / 197 | SV | 4 |
| 0x35 | Great Wall | datahdd | 199 / 200 | LC | 9 |
| 0x36 | Aquarium | datahdd | 194 / 195 | SEA | 1 |
| 0x37 | Downtown | datahdd | 201 / 202 | DT | 1 |
| 0x38 | Cyclotron | datahdd | 203 / 204 | SP | 1 |
| 0x39 | Suspension Bridge | datahdd | 205 / 206 | SB | 5 |

The xpr is `stage_<Files>.xpr` and the dat `s<Files>_dat.bin`. The ambience banks are
`env_<code>.wva` in datahdd.afs (entries 395-420): TE, AG, KL, NK, BL, GL, PO, PR, FC, MI,
MISP, MISM, MIAU, MIWI, NC, DS, BC, LC, OH, SB, SN, SV, DT, LT, SEA and SP. The codes
follow the stage files' codes without the tier suffix: AG serves AG1D / AG2 / AG1N /
AG2N, and GL, KL, OH, SN, PO and DS serve both of their tiers. Miyama has both MISP and
MISM. Find the bank that DOA2U's own loader queues for the stage before you assume it.

### 3.3 Difficulty

* **Single-area stages** (one ground setup) port the way Yozakura did: Danger Zone,
  Demon's Church, Miyama, Biolab, Burai Zenin, Island, Ray House, Aquarium, Downtown,
  Cyclotron, and the lower halves of White Storm and Dragon Hill.
* **Multi-area stages** (`SubStageID`) switch to another ground when a fighter is knocked
  through a floor, off a ledge or out of a window. This includes Aerial Gardens, Crimson,
  Opera, Koku An, Prairie, Shrine, Safari, Great Wall and Suspension Bridge. Dragon Hill
  upper uses `TransitionID` instead. Porting one needs all of the following:
  * every area's ground in the dat, and one LNK section pair per area;
  * DOA2U's transition logic (the fall-throw moves, `HandleStageFallThrowMoves`, the fall
    edges at floor values 6 and 7, the camera and fade during the drop);
  * a way into DOA3's own multi-tier machinery (its over-the-wall falls are per stage in
    `StartWallSplatReactions` 0xA7990 and `IsFullWallSplatType` 0xAB240).

  None of that exists yet. Treat it as a project of its own.
* **Damage floors** (Danger Zone) and **water or ice** need DOA3's floor materials:
  7 is a damage floor, 6 is water or snow. Check what DOA2U does on them before mapping.
* **Unusual stage effects** may need host rendering work, as Yozakura's glow did
  (`d3d8_post_glow.c`). Examples are moving props, breakable objects and animated cameras.
  Read the stage's UpdateAndDraw first and list every engine function it calls (11.1).

---

## 4. First, generalise the Yozakura code

Today every piece is written for one stage. Before adding a second one, turn the
constants into a per-stage descriptor and make each hook find "the current imported
stage" instead of testing for 0x58. Otherwise each new stage copies 3,700 lines.

### 4.1 What is Yozakura-specific today

| Where | Constant | Becomes |
|---|---|---|
| doa2u_stage.h | `D2S_STAGE_ID 0x58`, `D2S_XPR_NAME`, `D2S_DAT_NAME`, `D2S_SE_NAME` | per-stage DOA3 id and T: names |
| doa2u_stage.c | `s_file[]` (`stage_NC.xpr`, `sNC_dat.bin`, `spStgsel.xpr`, `env_NC.wva`, `game_se.wva`) | per stage: xpr, dat, env names **and archive** (partition 0 stages are in datadvd.afs; `find_entries` / `read_entry` read datahdd.afs only) |
| doa2u_stage.c | `X_GROUND_SETUP 0x140FA0`, `X_GROUND_SETUP_LEN 0x170` | the stage's setup function from `SetupFloorAndWalls` 0x143B10, and its length |
| doa2u_stage.c | `k_ground_block` 0xE0D690 / 0xE0D668, `k_ground_walls` 0xE0D65C / 0xE0D6FC | the same for every stage (they are `Ground::Data` / `Ground::OtherData` and the wall counts) |
| doa2u_stage.c | `wall_type()`, `floor_value()`, `LOW_WALL_TOP`, the type-23 cutting in `ground_out` | per-stage mapping tables (section 8) |
| doa2u_stage.c | `doa2u_stage_convert_dat`: `top[0] == 0x18` (6 sections), sections 1-5 copied | per stage: the section count and what each section is |
| doa2u_stage.c | `X_STAGE_ID_YOZAKURA 0x30` (Stage Select art), `k_step_surface {0,2,5}` | per stage: DOA2U id, the surfaces its footstep function returns |
| doa2u_stage.c | `s_floor2u` (one kept copy of DOA2U's floor values) | one per stage, or for the loaded slot |
| yozakura.c | `X_LIGHTS`, `X_FOG`, `X_FIGHTER_LIGHTS*` (`+ 0x30 * ...`) | `+ doa2u_id * stride` |
| yozakura.c | `X_STAGE_ROOMS` bank 0x30, flyby `X_YOZ_STAGE 0x30`, `X_SE_SPLAT_REC 0xF8` | per stage |
| yozakura.c | `X_BG8`, `X_SCENERY`, `X_FAR`, `X_RIVER_SPHERE`, `X_PETAL_GROUPS`, ... `X_TREES` (0x748xxx-0x74Fxxx) | Yozakura's own tables: each stage has its own set, found by reading its code |
| yozakura.c | `YOZ_STAGE_ROW 0x0F`, `ROW_TEMPLATE 1` (Forest), relocated table sizes (16 select rows, sprites 0x615 / 0x616, `STAGE_ENVS_N`), `ENV_DMY 27`, `FL_PROXY 0x36` | per stage: its row, its two sprites, its own unused dmy.bin bank id, a proxy stage |
| yozakura.c | `yoz_current()` (stage bank == 0x58) | "which imported stage is in the slot being drawn", or -1 |
| yozakura.c | everything from `camera_update` to `draw_ground` (the ported Yozakura code) | stays Yozakura's; the new stage gets its own file (e.g. `recomp/d2s_<name>.c`) |
| recomp_manual.c | `yoz_*` calls | a dispatcher (`d2s_*`) that calls the current stage's functions |
| rollback.480 gen edit at 0xA7EA7 | `yoz_low_wall_splat` | done, then removed: low walls follow DOA3 (0.1) |
| dip_switches.c | `DIP_2U_STAGES` (`Stages2U`) | one switch for all the imported stages (rollback.489) |

### 4.2 Suggested shape

```c
typedef struct D2SStage {
    uint8_t  doa3_id;           /* 0x4E-0x5D, a dmy.bin row */
    uint8_t  doa2u_id;          /* DOA2.xbe STAGE_ID */
    uint8_t  select_row;        /* its Stage Select row (0x0F, 0x10, ...) */
    uint8_t  proxy;             /* a DOA3 stage whose fighter-light slots it borrows */
    uint8_t  env_value;         /* g_aiStageSoundBankFiles value: its own unused dmy.bin */
    const char *xpr, *dat, *env;        /* DOA2U names in its archive */
    const char *t_xpr, *t_dat, *t_env;  /* T: names, '@'-prefixed, < 16 bytes */
    uint32_t ground_setup, ground_setup_len;   /* DOA2.xbe */
    uint8_t  (*wall_type)(uint8_t), (*floor_value)(uint8_t);
    /* the stage's code: */
    void (*loaded)(uint32_t slot), (*draw)(uint32_t work), (*frame)(void), ...;
} D2SStage;
```

The host side (doa2u_stage.c) keeps one `s_file[]` set per stage and serves all of them
from **one** provider. The kernel's memory-file layer has 4 provider slots and 3 are in
use (doa2u_costumes, doa3pp_costumes, doa2u_stage): do not add a provider per stage.

---

## 5. A DOA3 stage id and its file row

* DOA3 stage ids 0x32-0x4D are in use. **0x4E-0x5D** have rows in `g_awStageFileIDsHigh`
  0x3027F8 (6 bytes each, `{tgx, xpr, dat}`, ids >= 0x32) that point at `dmy.bin`, and the
  game never loads them. Yozakura took **0x58**; take another one.
* At boot, the row's xpr and dat become `0x8000 | name index` (`yoz_names_init`).
  `LoadFile` 0x85C40 opens `T:\<name>` for ids with bit 15. Its file id is in **EAX**,
  not on the stack.
* `LoadStageFiles` 0x86120 (AL id, BL slot) loads the xpr into bank `[0][slot*3+0x20]`
  and the dat into `[1][slot*3]`. `ProcessStagePreloadStep` 0x840D0 preloads the next
  dat into the same region.
* **The dat region is 1 MB (rollback.485).** Stock DOA3's `AllocateMemory` 0x8AA50
  (loop 0x8AAA0) makes one `VirtualAlloc(0x88000)` per stage slot. The dat region is
  `[1][slot*3]` at the base, 0x48000 bytes. The stage work area `[1][slot*3+1]` is
  base + 0x48000, used only by DOA3's own per-stage init (the switch in 0xE8290). The
  preload recorded a 0x48000 cap; `LoadStageFiles` and `LoadFile` have none. So a larger
  dat ran into the work area. The port now allocates **0x140000** per slot, puts the work
  area at **base + 0x100000** and sets the preload cap to **0x100000**. The guest heap
  still has about 15 MB free. Any DOA2U dat fits: the largest raw dat is Great Wall's,
  518,964 bytes. `LoadFile` reads whole 0x800 sectors, so allow for rounding. No section
  needs splitting to fit.
* `HandleStageDataLoaded` 0xE8A70 must set `g_awLoadedStageBySlot` 0x299D48[slot] to the
  id (`yoz_stage_loaded`). Its generated body would not, because the id is not in its chain.

---

## 6. Files: names, import, provider

### 6.1 T: names

* `yoz_names_init(next, max)` is called from recomp_manual.c (around line 3094), after
  the DOA2U costume names. Each stage takes 3 names (xpr, dat, sound bank) and returns
  the next free index. The table holds `TDATA_MAX_FILES` = 4096 names of 16 bytes
  (`g_tdata_names`), and DOA2U's costumes use the last 2048.
* Names start with `@` so that they can never collide with a disc file, and they must be
  shorter than 16 bytes. The Yozakura names are `@2stgNC.xpr`, `@2sNC_dat.bin` and
  `@2envNC.wva`.
* `yoz_names_init` is also where the boot-time work happens: relocated tables, the Stage
  Select row and art, flyby, rooms and sound banks. Each step logs why when it fails,
  and any failure turns the stage off.

### 6.2 Import

* `doa3_ui.cpp` (`d2imp`, `XisoWanted`, `Imported()`, Remove) copies `datahdd.afs` and
  `DOA2.xbe` with the costume archives. It checks each file's size and FNV-1a 64
  (`DOA2U_HDD_*` in doa2u_stage.h, `DOA2U_XBE_*` in doa2u_xbe.h).
* A stage in **datadvd.afs** (partition 0) needs nothing new to be imported, since the
  costume import already copies that archive. It does need `find_entries` / `read_entry`
  to open that archive as well.
* `doa2u_stage_imported()` gates the stage. Keep that gate.

### 6.3 Provider

`provide(xbox_path, &size)` matches the base name against `s_file[].name`, then reads,
converts and caches the file under a critical section. It logs `converted` or
`conversion failed: <why>`. A failed conversion is remembered, so the game sees a missing
file and the stage is not loaded again. Each converted file stays in host memory for the
session.

---

## 7. The XPR converter (`doa2u_stage_convert_xpr`)

Both games use `XPR0` with an `MDL\0` block, but the object layout differs.

* **DOA2U object:** `OBJ\0` with a 0xA0-byte header and 4 vertex-stream slots at +0x20.
  * Materials are tagged 0x80000000, with their size **in bytes** at +4.
  * Texture stages are at +0x70.
  * The draw range (stride, slot, start, count, flags) is in the record's last 16 bytes.
* **DOA3 object:** `OBJ\0` with a 0x60-byte header and the bounding sphere at +0x50.
  * Materials have their size **in dwords**.
  * Strip records (stride, start, count, cull) follow the texture stages.

The converter keeps the resource table and the data block as they are. It re-lays each
object as follows:

* stream map `{0, 2, -1, -1}`: DOA2U stream 1 (vertex colours, stride 0x18) becomes DOA3
  stream 2, drawn with mode 2;
* material modes from DOA2U's SpecularityType (+0x68: bit 0 lighting, bit 1 specular)
  for stream 0: lit + specular -> 0, lit -> 4, unlit -> 2. These are DOA3's modes as
  0x17E8F0 reads them (0 = LIGHTING + SPECULARENABLE, 4 / 6 = LIGHTING, 2 = neither;
  rollback.494; before that, metal lost its highlights);
* strips through `strips_for`;
* cull from the flags.

Things another stage can hit:

* **Streams 2 or 3** fail the conversion with "uses DOAU stream N". Find out what they
  hold (UV2, normals, bump) and whether DOA3 has a mode for them.
* **More than 640 objects** (`nobj > 640`), or materials over 4 texture stages.
* Material features with no DOA3 equivalent: environment maps, bump, special blend
  modes. Compare against a DOA3 stage that uses the same effect (the DOA3 disc's stages
  are in `D:/Users/gyaru/Emulation/ROMs/XBOX/doa3.1`).
* **Object ids are DOA2U's.** The stage code refers to objects by index, so keep the
  order exactly.
* **Colour-stream objects** (DOAU stream 1 -> DOA3 stream 2, stride 0x18) have no
  stream 0. Anything that binds an object's stream itself must pick the stream:
  `d2s_mirror_object` uses `d2s_obj_stride` (rollback.494; before, it drew such objects
  from stream 0's empty slot, off-screen). A vertex declaration for them must use
  the 0x18 layout (position, D3DCOLOR, uv). Under a fixed-function shader the FVF
  must follow the stream too: DOA2U's DrawStageObjects_ / DrawObjectEx set it per
  stream (0x287090, table 0x7B01B8: 0x112 for stride 0x20, 0x142 for 0x18; not under
  flag 0x800000, a program's draw). Since 2026-12-20 `d2s_mirror_object` does the
  same when the current shader is an FVF and puts the caller's back after the draw.
  Before, a colour-stream object drawn under 0x112 took its uv from the colour and
  the next vertex, and had no vertex alpha. Ray House's floor pools (object 3, the
  laser patterns masked by the vertex alpha) were tiled over every wall and floor at
  full strength, and its glare cone 0x22 was drawn the same way. A vertex program keeps its own declaration.
* **ALPHAKILL** (texture-stage state 11, NV2A TEXCTL0 bit 2) is honoured by the host
  combiners since rollback.494: a texel with alpha 0 is discarded. DOA2U uses it for
  masks (the shimmer's stage 1); set it back to 0 after the draw.
* **Textures stay in the low heap under 64 MB.** The D3D library's physical mask is
  26-bit: texels above that draw blank. This matters for any texture you build yourself
  (Stage Select art, render targets).

Verify by converting once and checking the log line, then loading the stage with the
stage code disabled. Each object should draw in place, even if unlit.

---

## 8. The dat converter and the ground

### 8.1 The ground block

DOA3's `SetupFloorAndWalls` 0xDBA40 fills the floor code's ground block at 0x9B80E0-0x9B8110.
It holds min/max x and z, cell, ref y, the base and grid pointers, counts x and z, the
vertex and definition pointers, and the wall count. The generated body knows nothing of
a new stage, so `yoz_after_floor` (the override runs the original body first) fills it
from:

* **DOA2U's own setup function for the stage**, replayed from `DOA2.xbe`
  (`doa2u_stage_ground`). These functions are straight-line constant stores (`movss xmm,
  [const]` / `movss [field], xmm`, `mov dword [field], imm32`) into `Ground::Data`
  0xE0D690 and `Ground::OtherData` 0xE0D668 (`{cell, height scale, ref y, min x, min z,
  max x, max z, count x, count z}`), plus the wall counts 0xE0D65C / 0xE0D6FC. The replayer
  needs all 9 fields and the wall count for both grounds. Some setup functions write
  only one ground, or compute a value; check the function before you trust the replay.
  `Crimson::SetupCrimsonLower0` is named, so it may be more than stores.
* **the converted dat** for the pointers. The wall count is taken from the dat when the
  converter changes the number of walls, as it does when it cuts them.

Height of a cell is `(cell & 0xFFF) / 1024 + ref_y + 1.0`, in both games. Leaving out the
`+ 1.0` gives wrong wall heights. The floor value is `(cell >> 12)`.

### 8.2 The dat

DOA2U's `sXX_dat.bin` begins with a section table (`top[0]` = 4 * the section count;
Yozakura has 6 sections). Section 0 is the ground table:
`{grid, wall vertices, wall definitions}` for the main ground, then the same for the
other ground. Yozakura's other sections:

* 1-4: the river's ripple grid;
* 5: unknown, copied.

The other ground is the bridge, held in section 0 and written out as LNK section 6.

The converter writes DOA3's form, an `LNK\0` container with **7 sections**:

* 0: the main ground `{grid, wall vertices as (x, z), wall definitions, end}`;
* 1-5: DOA2U's sections as they are;
* 6: the raised ground.

`yoz_after_floor` requires `LNK` and at least 7 sections.

For a new stage, find out:

* **how many sections the dat has and what each is.** Read `InitStageCollisionData`
  0x144F70, `GetStageData` 0x2650B0 and the stage's own Init, which picks its sections up.
* **whether it has a raised or other ground**, and whether its code uses it. Yozakura's
  bridge (y 4.02) is converted but not yet handed to DOA3's floor code. DOA3's side of
  this is still an open question.

### 8.3 Floor values

| | DOA2U (`GetFloorTypeAtXZ` 0x1448C0) | DOA3 (`GetFloorMaterialAt` 0xDC6E0) |
|---|---|---|
| Outside | > 14 (15) | bit 3 set (8) |
| Ground | anything else; the stage's footstep function may tell values apart (Yozakura: 0 earth, 8 paving) | bits 0-2: 0 normal, 4 flat, 5 other ground, 6 water / snow, 7 damage |
| Specials | 5, 6, 7 (6 / 7 the fall edges of `HandleStageFallThrowMoves`), 10 / 13 raised ground | — |
| Slippery (a hit fighter slips) | 5, 6, 9 (0x104AE0, called through 0x14B400) | 6 (0xA9AD0, from 0xB75C0; on STAGE_SNOW also 0) |

DOA3 tests **every bone of every fighter** against the floor each frame
(`ProcessFighterWallContacts` 0x93210). A bone over a value >= 8 counts as a hit on the
nearest wall (`QueryNearestWallForBoundary` 0xDC7D0). Two consequences:

* a DOA2U ground value >= 8 kept as is splats fighters in the open. Yozakura's paving was
  value 8;
* DOA2U's outside value 15 reads as `15 & 7` = 7, a damage floor.

**Pitfall (2026-12-12):** never put `{ 0, 0 }` in a floor or wall map. It is `END`, and
`map_value` stops there. Downtown, Island, Miyama and Ray House began their floor maps
with it ("0 stays 0"), so none of their values were mapped. Island's wet-sand shore (8) and
its outside cells (15) reached DOA3 as "outside": every bone over them counted as a hit on
the nearest wall, a push-out bounce in the open (the user's report). An unlisted value is
kept as it is anyway.

**Method:** dump the grid's values with their counts and where they lie (a quick image
helps). Read the stage's footstep function and any code that reads the floor. Then map
each value to the DOA3 material that behaves the same.

* **Check every behaviour a value has**, not just footsteps: slip (above), damage (DOA3
  7), the fall edges. Koku An's courtyard snow (DOA2U 5 / 6) was first mapped to DOA3 5 /
  6 for the footsteps alone, so half of it did not slip; it is all DOA3 6 now (the
  footsteps still read DOA2U's 5 / 6 from `s_floor2u`).
* Test it: DOA3's slip test 0xA9AD0 takes the fighter in EAX and returns AL 1 on a
  slippery floor; count its frames for each fighter over a scripted fight. Keep DOA2U's values (`s_floor2u`)
for anything that still needs them (footsteps). Log the counts.

### 8.4 Wall types

| | DOA2U | DOA3 |
|---|---|---|
| Not a wall | <= 0xE (floor edges), 0xFE (outer bound) (`IsFloorEdgeWallType` 0x144F50) | <= 7, 0xFE |
| Splats | 0x12-0x15, 0x17, 0x18, 0x1A, 0x1B, 0x1F, 0x20, 0x22, 0x26 (`IsSplatWallType` 0x102430) | 0xA-0xD, 0x10, 0x11, 0x14, 0x15, 0x18 (`ClassifyWallSplatOnWallHit` 0xA8EC0) |
| Wall, no splat | e.g. 0x10 | 8 |
| Low walls | **by height**: 0x14, 0x15, 0x17, 0x18, 0x1F, 0x20, 0x26 under 1.2 tall (`IsLowWallSplat` 0x1062E0; 0x1A / 0x1B always; 0x1F / 0x20 always on Miyama) | **by type**: 0x14 / 0x15 (`IsFullWallSplatType` 0xAB240), plus stage-dependent 0x10 / 0x11 / 0xC / 0xD / 0x18 |
| Fall over the wall | 0x14, 0x15, 0x26 (`IsFallOverWallType` 0x102480), per stage | 0xC, 0xD, 0x18, per stage |
| Query type 2 skips | `IsWallSkippedByQuery2` 0x33BC0 | <= 7, 8, 10, 12, 14, 16, 20, 22 |

A wall's height is its vertices' y (interpolated) minus the ground height there
(`QueryWallForRange` 0x1473E0). DOA3's walls have no y at all.

**Low fall-over walls (2026-12-24).** A DOA2U fall-over wall (0x14) can also be a half wall:
DOA2U tests its height as well (`IsLowWallSplat` 0x1062E0, `IsWallTallEnough` 0x106360).
Aerial Gardens' railings are. DOA3's 0x18 is a full wall on an imported stage, so every wall
throw connected on them. Map 0x14 to `RAIL` where it leads to a fall (doa2u_stage.c): the wall is
cut at 1.2 like `CUT`, into 0x18 (full) and **0xD** (low). On imported stages 0xD means only
that. It is DOA3's own Lorelei wall, both fall-over and low:

| DOA3 rule | On a 0xD wall | Hook |
|---|---|---|
| splat 0xAB240 | the low wall's bend, row 7, when it is no fall | `d2s_low_rail` |
| wall search 0xAB2E0 | skipped by moves that need a full wall | `d2s_low_rail` |
| wall throws 0xAB380 | only the throws marked low (0x21E3F8 +0x11) | `d2s_low_rail` |
| wall throw into a fall wall 0xABB40 | goes over it on DOA2U's 0x101B80 stages | `d2s_fall_over_stage` |
| throw over the rail 0xA9BD0 (0x9B270C, list 0x2D33A0) | on DOA2U's 0x101CE0 stages | `d2s_rail_stage` |
| stage-fall throws 0xA96A0 | a fall-over wall is an open edge, same stages | `d2s_rail_stage` |

0x101CE0's stages are Aerial Gardens, Suspension Bridge and Crimson's top area 0. All but 0xABB40
(an override) are gen hand edits in recomp_0002.c. The log says "N low fall-over wall piece(s) ->
DOA3 0xD". Koku An's panels are 2.35 and stay 0x18. Testing: `DOA3_D2S_HIT` logs the wall rules'
answers per type; `DOA3_D2S_THROW="char,move"` (hex) turns that character's throws into one
move, and `DOA3_D2S_PAD=4` holds P1's guard so the CPU throws.

**Camera walls (2026-12-12).** Query type 2 is the camera's in both games: DOA2U's
`ConstrainCameraToStage` 0x39390 (plus its camera scripts and the win-pose orbit), and DOA3's
camera code 0x22520-0x35500. No fighter code asks for it; fighters use types 0 / 3, which see
every wall type above 0xE (DOA2U) or 7 (DOA3) except 0xFE. 0xFE is a camera-only bound in both
games. The type you pick for the fighters can show the camera a wall DOA2U's camera ignores, or
hide one it sees. Koku An's walkway panels (DOA2U 0x14, mapped to 0x18) held DOA3's camera
where DOA2U's swung past them. You don't have to pick types for the camera:

* the converter keeps each wall's DOA2U type in byte +7 of its definition, a byte DOA3 never
  reads;
* the 0xDC7D0 override (recomp_manual.c) gives each wall DOA2U's camera answer for a type 2
  query on an imported stage.

The algorithms differ beyond the type sets: DOA2U casts one ray from the look-at point to the
camera (0x148150), while DOA3 runs several nearest-wall queries. Those algorithms are left as
DOA3's.

**Method:**

1. Dump each wall type's count and, for the height-checked types, the height along each
   wall (32 samples, the ground formula above).
2. Map each type to a DOA3 type with the same behaviour. Yozakura's mapping was
   16 -> 8, 18 -> 10, and 23 cut at 1.2 into 0x14 (low) and 10 (full).
3. Where a single DOA2U wall is low in places and tall in others, cut it where the height
   crosses 1.2. `ground_out` does this for one type: it adds vertices after DOA2U's and
   logs "walls: N of DOA2U's, M after cutting".
4. Check every DOA3 reading of the type you chose. `IsFullWallSplatType` has
   **stage-specific** branches (a jump table on 0x33-0x3E, stages 0x34 / 0x35 / 0x3F, 0xC,
   0x29). A new id over 0x4D falls into its default, so check what the default does for
   your types.

### 8.5 The splat itself

* `g_awWallSplatMoves` 0x2D3C48 (DOA3) holds DOA2U's rows 0-10 (0x440E88) in order, then
  DOA3's own rows:
  * row 0: a wall splat;
  * row 5: a side hit;
  * row 7: the low wall's bend over it (0x2D3C80);
  * rows 9 / 10: DOA2U's prop 0x22 rows;
  * 0x2D3CA8: DOA3's close splat;
  * 0x2D3CB0 onward: castle and ledge falls.
* `StartWallSplatReactions` 0xA7990 gives a **standing fighter within 2.5 of any wall**
  DOA3's close splat (0x2D3CA8) before it looks at the wall's kind. On a low wall
  (0x14) the next hit into it gives row 7, the bend over it. That is DOA3's half-wall
  behaviour, and the user chose it for imported stages (0.1). So leave 0xA7990's low-wall
  path alone. The hand edit at 0xA7EA7 (`yoz_low_wall_splat`, later
  `d2s_low_wall_splat`) that sent every hit straight to row 7, as DOA2U does, is removed.
* **Prop reactions.** 0xA7990's first switch on the stage bank (loc_000A79C4) picks a
  prop reaction for Forest and Lost World. `d2s_prop_reaction(f)` sends an imported
  stage's hit to Lost World's case (0x11AAE0, `HandleLostWorldPropImpact`) when the prop
  index at 0x9B2458 + f * 4 has its bit set in the stage's `D2SProps.hit_react`. The same
  call sits at loc_000A7BE2. Rows 9 / 10 are DOA2U's prop 0x22 rows, and Lost World's
  reaction is row 10.
* **DOA2U's secondary fall-over group.** DOA2U's `CheckSecondaryFallOverStage` 0x101C00
  (stages 3, 0xD, 0x1F, 0x30 Yozakura, 0x31, and Koku An in SubStageID 1) changes how a
  thrown fighter meets a wall: no splat, the throw carries on. DOA3 kept the same rule as
  the group 0x37 / 0x40 / 0x43 / 0x4C, tested in 0xA7990, 0xA8B10 and 0xABA50 (0xABB40
  calls it). `d2s_secondary()` answers DOA2U's test for the current imported stage, and
  hand edits add it to those three places. Note that 0x93210 and 0xA9BD0 also test the
  group, but they are DOA3's own additions, not DOA2U's rule: leave them.
* Not ported: DOA2U's `IsWallTallEnough` 0x106360, which makes moves that need a tall
  wall skip low ones (e.g. Hayabusa's wall throws). The over-the-wall falls (state 4) are
  DOA3's (Koku An: KOKUAN_PORT.md). On a stage without a fall case, state 4 is the
  danger-wall hit: see section 27.2 for DOA2U's danger group.
* `g_abWallHitType` 0x9B2894 (DOA3) and 0xDF3E1C (DOA2U) hold the wall type per fighter.
  `g_flWallHitDistance` is at 0x9B2744 (DOA3) and 0xDF3C74 (DOA2U).

### 8.6 Danger zones and boundaries outside the dat (rule 7)

Converting the dat is not the whole story. DOA2U's `CollideWithStages` (call at
0xEA208) also asks `QueryStageBoundaryAndDangerWalls` 0x105380 for a wall type, and that
function holds **per-stage code and shapes that are in no dat**. It has four branches:

1. **A hit or throw toward a wall.** The fighter is hit or thrown toward a wall
   (`DangerZoneStateBak` HIT_TOWARDS_WALL / THROWN_TOWARDS_WALL), has an impact pending
   (`g_abWallImpactPending`) and is in the air moving toward the wall. The function
   returns `g_abWallHitType` and `g_anThrownWallAngle`.
2. **The thrown-to-wall flag** (0xDF3E24) with `StageInteractionEnabled`: the same result,
   and it sets the state to THROWN_TOWARDS_WALL.
3. **Fall edges.** While `FallingState` is FALLING and no stage transition is running,
   per-area fall edges apply. These are polyline sets by stage and `SubStageID` /
   `TransitionID`, tested by `QueryBoundaryPolylines` 0x105080 (sets of `{(x, z) points *,
   u8 count}`) or by FUN_00101620 / FUN_001016A0. A hit returns 0x19 and reflects the air
   velocity off the edge at half speed. To port the reflection, use DOA3's air velocity
   (`g_flAirVelocityX` / `Z`, 0x5CE7D8 / 0x5CE764). Reflect only while
   `IsFighterOnAirTrajectory` 0xA28C0 (EDI the fighter, result in AL; DOA2U 0xF3080)
   says so, and only the component moving into the edge: v -= 1.5 * n * normal. Koku An's
   `fall_edges` does this.
4. **Move-dependent boundaries** (ported to DOA3's rule, 0.1 and below). When
   `GetBoundaryMoveRequirementMatch` 0x10B960 matches (one of three move-requirement lists
   at 0x6AC84C / 0x6AC844 / 0x6AC7E8, tested for the opponent against this fighter),
   per-stage polyline sets return wall type **0x11**. Both fighters get NoMove when a new
   animation starts. In play: a throw or hold that lifts the fighter is stopped by a roof
   beam or an eave. Stages with these sets:
   * White Storm lower;
   * Aerial Gardens;
   * Crimson top and lower;
   * Opera and Burning Opera;
   * Demon's Church;
   * Koku An;
   * Dragon Hill upper (by `TransitionID`);
   * Biolab;
   * Burai Zenin;
   * **Yozakura**: match 1 uses 5 sets at 0x440A38, matches 2 and 3 use 4 sets at
     `*0x6A8070`;
   * Shrine;
   * Great Wall (`TransitionID` 8);
   * Aquarium;
   * Downtown (match >= 2).

The Danger Zone stage also has code of its own: `DangerZone_Init` 0x18D020,
`DangerZone_UpdateAndDraw` 0x18D310 and `DangerZone_Lifecycle` 0x18A870. Other stages may
have hazard code of their own in their UpdateAndDraw. The effect inventory (11.1) finds
it.

**For a port:**

* find DOA3's counterpart of the query and of `CollideWithStages`, and the DOA3 per-stage
  hazard code (damage walls and floors: floor material 7, wall types and their handlers);
* read the stage's polyline sets and requirement lists from DOA2.xbe;
* hook the query for the new id;
* map what type 0x19 does onto DOA3 behaviour that matches, as in 8.4;
* hand the move-dependent sets (branch 4) to DOA3's rule, below.

Koku An's fall edges (branch 3) are ported, with the reflection.

**Move-dependent boundaries in DOA3** (0xAA8C0, the same query; its stage switch is on
the StageBank id - 0x34, up to 0x18):

* Ice Cave, Tao, Pancratium, Azuchi's room and others test DOA3's own airborne-throw
  lists with `sub_000AC950` (ECX the list, EDI the opponent's Player record, as DOA2U
  tests the opponent): 0x2D2F40 (20 entries: characters 4, 0x11, 0xD, 5, 0xB, 9) and
  0x2D2F90 (character 6 move 0x14C, character 0xB move 0x1D5).
* On a match, 0xAA6A0 walks `[begin, end)` of the same 8-byte sets DOA2U uses
  (`{float (x, z) points *, u8 count}`), at the fighter's physics position (0x5985A0 +
  fighter * 0x110, x at +0, z at +8). A hit is type **9** and, when MEM16(0x9B2690 + 2f)
  is 1, both fighters held (0x9B2544).
* Both walks take the nearest segment and count the point inside when it lies on the
  segment's positive side (cross(segment, point) > 0). DOA2U also hits in some vertex
  regions (0x105080's corner tests); DOA3 never does, so the two differ only right at
  a polyline's corners.

To port a stage's sets:

1. Add its DOA2U id and areas to `move_bounds_src` in d2s.c (the table address and set
   count 0x105380 picks for each `SubStageID`). `move_bounds_load` copies the sets and
   their points from the player's DOA2.xbe into guest memory at boot.
2. Nothing else: the rollback.484 hand edit at 0xAA8C0's switch asks `d2s_move_bounds`
   for the current imported stage and area, then runs DOA3's Tao case (both lists) on
   those sets.
3. Check it with a sweep. Call 0xAA6A0 over a grid of points and print the hits. Then
   run a fight that skips the lists for a moment: the fighters must be pushed out to
   the sets' edges.

Koku An: area 0, 24 sets at 0x440878 (the walkway's beams); area 1, 1 set at 0x440960
(the courtyard's eaves, a band about 2 wide inside its rim).

**A stage whose sets depend on DOA2U's match level** takes the group for levels 2 / 3.
DOA3's lists are air throws, and an air throw always meets those sets (the user's rule,
2026-12-08). Yozakura: level 1 picks 5 sets at 0x440A38, levels 2 / 3 the 4 at
`*0x6A8070`. That pointer is static in DOA2.xbe (0x440A40, the same sets less the first,
a short corner at z 5.3..7.64). Read the pointer from DOA2.xbe; don't write the address it
points to. The 4 sets give:

* a band under the bridge (z -8.63..-2.53, x -4.8..5);
* the far edge (z < -21);
* a post at x -12..-10.4.

In a forced test, fighters stopped at z -2.50.

**A broken wall's new type** is the converted equivalent of the type DOA2U gives it, not
a guess. Koku An's doors become DOA2U 0x16, the open space, when they break, and that is
DOA3 0xE. Writing 8, a no-splat wall, kept the broken door solid.

---

## 9. Tables that end at stage 0x4D

Every DOA3 per-stage table below stops at 0x4D. A new id reads past it: garbage, a
neighbour's data or a crash. There are three ways to handle a table:

* **(R) relocate:** copy the table to a guest allocation with room for the new id, and
  rewrite every literal address into it in the generated code (section 16.3);
* **(O) override:** take over the reading function for the new id;
* **(P) proxy:** borrow a real stage's slot for the duration of the call and restore it.

| Table (DOA3) | Address | Row | Yozakura | New stage |
|---|---|---|---|---|
| Stage file ids (high) | 0x3027F8 | `{tgx, xpr, dat}` 6 B | rows 0x4E-0x5D already exist (dmy.bin): written in place | write its row |
| Stage Select rows | 0x29C960 | 16 B | **R** `g_stage_rows` (16 rows; Yozakura row 0x0F) | grow the copy; give it row 0x10+ |
| Menu sprites | 0x3049B8 | 12 B, 0x615 of them | **R** `g_sprite_rects` (+0x615 name, 0x616 preview) | +2 sprites each |
| Stage Select cameras | 0x3EC910 | `{u16 ids, count}`, ids >= 0x32 | **R** `g_stage_cams` | add its entry; append its scripts |
| Reverb rooms | 0x299AD8 | `{room, slow-mo room}` by stage bank | **R** `g_stage_rooms` | add its row |
| I3DL2 presets | 0x2D3EB8 | 0x30 B, 51 of them | **R** `g_i3dl2_rooms` (+2 DOA2U rooms as 51, 52) | append its rooms |
| Stage sound banks | 0x303B48 | int, read for 0x32-0x4D; bound 0x4D | **R** `g_stage_envs` (0x100 entries) + `g_stage_env_last` | its own value; the bound = highest imported id |
| Stage lights | 0x2BCDE8 | 4 lights of 20 dwords | **O** `LoadStageLights` 0xBC530 | DOA2U's row |
| Fog | 0x2BAE48 | 8 dwords | **O** `SetStageFog` 0xBD830 | DOA2U's row |
| Fighter lights | 0x2BF0E8 / 0x2C13E8 (+ (id - 0x32) * 0x140) | 0x140 B | **P** around `LoadFighterLights` 0xBC680 (proxy 0x36) | DOA2U's two rows via a proxy |
| Stage draw params | 0x2999F8 | — | **O** in `yoz_draw_current` (0x1800 / 0x1E00) | take the common pair or the stage's own |
| Surface for sound | `GetStageSurfaceForSound` 0xE90B0 | switch | **O** `PlayFootstepSE` 0x99B30 | its own surface function |
| Stage props | 0xE8DC0 / 0xE8E60 / 0xE8F60 / 0xE8FD0 | switches | **O** (`yoz_prop_*`) | its own, or none |
| Prop wall type | 0xDCED0 / 0xDDDF0 | 0xB / 0x18 | **O** (`yoz_props_on`) | as its props need |
| Full or low wall | `IsFullWallSplatType` 0xAB240 | stage branches | converted types only | check its default branch |
| Load / unload | `HandleStageDataLoaded` 0xE8A70, 0xE8C40 | if-chains | **O** 0xE8A70 | the same; check 0xE8C40 if it allocates anything |
| Draw | `DrawCurrentStage` 0xE8590 | if-chain | **O** | the same |
| Tag jump-in points | 0x21F9A0 | `{id, radius, points *, count}` rows to a negative id | **R** `g_tag_jumpins` (rollback.492, section 27.1) | automatic: DOA2U's row from 0x6AD790, if it has one |

Not done for Yozakura, and still to be looked at for any stage:

* **BGM**: DOA3 picks its own track.
* **The world-map place**: Yozakura's row copies Forest's (Japan).
* **Story and Survival stage lists**, and the **random-stage tables**: required by rule 8
  and section 10 (5-6). Yozakura is only in the single fights' list, before Random; whether
  Random and the automatic modes can pick it is still to be checked.
* **Replay** stage handling: required by rule 10. Neither Yozakura's nor Koku An's state
  has been checked in replays yet.
* **Win-pose and intro cameras**: Yozakura works with DOA3's generic ones.
* **The unload chain** 0xE8C40.

**How to find more:** search the generated code for compares of the stage id against
0x4D (`CMP_A(..., 0x4D)`) and for literal addresses in the 0x29xxxx-0x30xxxx and
0x3Exxxx data ranges indexed by `id * k` or `(id - 0x32) * k`. Check every hit against a
new id.

---

## 10. Stage Select

1. **Row.** Rows are 16 bytes:
   `{random, id, id, id, u16 name sprite, u16 preview sprite, u16 map x, u16 map y, u16 flags}`.
   `yoz_names_init` copies a template row (Forest's, for the map place and flags) and
   writes the id three times.
2. **List.** `yoz_stage_list`, after the list builder 0xCD620, adds the row before Random
   (row 0x0E) when the dip switch is on. It only touches the single fights' list (it
   starts at row 0; Tag's starts at row 9). The carousel is `g_abStageSelectOrder` 0x9B76C4
   and its length is at 0x29CA5A. The builder returns the count in AL, so raise that too.
3. **Name and preview.** These are DOA2U's own art, from `spStgsel.xpr` (datahdd.afs).
   The Stage Select row gives the stage's two sprite ids (`set << 16 | index`), and the
   sprite set gives `{x0, y0, x1, y1, set << 16 | texture}` for each. The textures are P8
   swizzled with their own palettes.
   * `doa2u_stage_select_art` cuts the name (it drops DOA2U's "THE", since DOA3's names
     have none, and right-aligns it in A8 256x16) and the preview (A8R8G8B8 128x64).
   * yozakura.c makes the two textures, in the low heap under 64 MB, with 8-byte slots of
     their own, plus the two sprites.
   * DOA2U's 21 select rows do not cover every stage. A stage with no row of its own needs
     its art from elsewhere in the sprite sets (Miyama: 0x5003D / 0x5000E, in
     `doa2u_stage_select_art`).
4. **Flyby.** DOA3's Stage Select shows the stage under the cursor through camera mode 3
   (`ProcessScriptedAnimationCamera` 0x33F20), using a script picked from
   `g_aStageSelectCameraLists`. DOA2U's menu stage scroll runs the same system from
   0x63FC90 + stage * 8. `stage_select_flyby` copies the stage's script and its four
   channel scripts (look-at, position, roll, field of view) from DOA2.xbe and renumbers
   the opcodes:
   * DOA3 has no camera shake (15 / 16), screen effect (17) or tag (18), so they become its
     no-op 7;
   * DOA3 inserted a vector channel op 7 and a scalar one 6.

   It then appends them to DOA3's tables (every reader goes through the pointers at
   0x3DCAFC + 8 * k) and adds the stage's entry to the relocated `g_stage_cams`. Without
   an entry the camera reads garbage and freezes.

   **The reel must look as DOA2U's does** (rule 8). The right camera is not enough: the
   stage is drawn there by the same draw code as in a fight, so fight-only behaviour leaks
   into it. Read how DOA2U draws the stage during its menu scroll (0x63FC90's user, and
   whatever the stage's UpdateAndDraw does when no fight is running), then match it:
   * **Transparent objects don't fade during the reel.** A fade driven by the fight
     camera or the fighters (an object faded when it comes between the camera and a
     fighter, or by distance) has no business in the flyby. Draw them as DOA2U's scroll
     does.
   * Effects, props, sounds and animations run in the reel only where DOA2U's scroll runs
     them, with the same state at the reel's start (no leftovers from a previous fight or
     reel).
   * Every shot of every script plays to its end, loops as DOA2U's does, and shows no
     pops, missing objects or half-loaded textures.

   Compare each shot side by side with DOA2U's scroll, by screenshots at the same times.
5. **Tag and singles** (rule 8). Give the stage its category: singles, Tag or both, as
   DOA2U offers it, or as the user decides. Add its row to each list it belongs to. The
   list builder 0xCD620 makes both (singles from row 0, Tag from row 9). Check that the
   cursor, the carousel `g_abStageSelectOrder` 0x9B76C4, its length at 0x29CA5A and the
   count returned in AL all match the list shown, in both lists.
6. **Random and automatic picks** (rule 8). Find every place DOA3 picks a stage for the
   player:
   * Random on Stage Select. A row's first byte is its random flag, and the pick may read
     its own table or the shown list;
   * the stage pools of the modes without Stage Select (Arcade / Story, Survival, Time
     Attack, Team, Watch, CPU fights).

   For each one, read the code in Ghidra and note its table and how it bounds the stage id.
   Many stop at 0x4D (section 9). Then add the stage under its category, or relocate the
   table. Write each pick path into the port document. Test each one in a scripted run
   long enough that the stage comes up (the log names the stage loaded), then by hand.

Test with `DOA3_AUTOPAD=1 DOA3_YOZTEST_MODE=7`, which goes to Sparring's Stage Select,
puts the cursor on the row and takes screenshots. Take them across the whole reel and
compare with DOA2U's scroll (4). That covers singles only: check the Tag list, Random
and the automatic modes (5, 6) as well.

---

## 11. Loading and drawing: porting the stage's code

### 11.1 Read DOA2U's code first

The stage's `StageDrawFuncTables` entry gives Init, UpdateAndDraw and Lifecycle.
Yozakura's code fills 0x1E3BD0-0x1E7350 in DOA2.xbe: 13 Init functions, 34 for
UpdateAndDraw, plus Lifecycle. Name every function in Ghidra as you read. Then list:

* **its tables** (scenery lists, fade groups, particle groups, instances, colliders).
  These are read from DOA2.xbe at boot (`tables_load`), never pasted;
* **the shared engine functions it calls.** For each one, find DOA3's counterpart or carry
  it over. Yozakura needed several:
  * the post-FX targets, which DOA3 lacks; they became the host glow;
  * `SetExtraEffectFunc` 0x286B40, which became the effects list;
  * `DrawStageObjects`, `InitStageChainObjects`, the matrix stack, fog, the stage SE
    interpreter.

**The effect inventory (rule 4).** Before writing any stage code, walk the call graph
from Init, UpdateAndDraw and Lifecycle down to the shared engine. Also cover the
callbacks they register: `SetExtraEffectFunc` slots, the prop interface, the surface SE
function and the stage SE rows. Make one list of effects from that walk. For each
effect, record:

* its DOA2U functions and tables, named in Ghidra;
* whether it runs in fights or only in cutscenes;
* the DOA3 or host mechanism it will use.

Copy the list into the port document's Status table, one row per effect, and mark each
row done only after it has been seen working in a fight.

For Yozakura the list was:

* ground and scenery with visibility fades;
* fade props and their lights;
* wind;
* falling, kicked-up and floating petals;
* the river (surface, UV scroll, ripples, reflection);
* glow;
* the cherry trees' blossom showers;
* ambience, the wall-splat thud and footsteps.

The timed props and a glow variant run only in cutscenes, so they were left out and
recorded as such.

**The interaction survey.** The stage's own code is not the whole inventory. DOA2U's
shared fighter and wall code also tests stage ids. Make this survey for every port:

1. Grep DOA2U's gen (`C:/Users/franc/DOA2U-Recomp/doa2u/src/recomp/gen`) for the stage
   read: `0x87CFA4`, the stage table, indexed by `MEM8(0x8783A9)`. Do the same for the
   SubStageID and TransitionID reads.
2. Decompile each function that reads the stage, and list each test that names your
   stage's id or a group it belongs to (for example `CheckSecondaryFallOverStage`
   0x101C00 and `IsStageFallOverWallAllowed` 0x101B80).
3. Find each function's DOA3 twin. Grep DOA3's gen for **dead tests of DOA2U ids**:
   DOA3 kept some of DOA2U's code with its ids, so a test such as
   `CMP_NE(LO8(eax), 0x13)` (Koku An) is in 0xA7990, 0xA8B10, 0xA96A0 and 0xA2AF0, even
   though no DOA3 stage has that id. Those dead branches show where DOA2U's rule lived,
   and often DOA3 kept the rule's code as well.
4. For each rule, decide one of these:
   * it is shared: a `d2s_*` call, hooked once;
   * it belongs to one stage: the stage's own file (`nk_*`);
   * it is left out by the user's decision (0.1).

   Record each one in the port document.

Koku An's survey found the following:

* the near-wall band, `CheckKokuAnFallNearWall` 0x1019F0: `nk_fall_band`, edit at 0xA7820;
* when a wall hit becomes the fall, the keep conditions in 0x107B60 / 0xA8B10:
  `nk_fall_kept`;
* no stage-fall throws on the walkway, 0x104310 / 0xA96A0: `nk_stage_fall_throw_off`;
* the fall-edge bounce (8.6);
* the secondary group (8.5): `d2s_secondary`;
* the body-fall second sound (13.3): `d2s_body_fall`.

Init carves its work areas out of the **stage XPR buffer** (Yozakura:
+0x5E0000...+0x5F1000). The converted XPR has a different size, so allocate your own
work areas instead (`xbox_HeapAllocHigh`, at boot).

### 11.2 Hooks

* **Load:** `yoz_stage_loaded` (HandleStageDataLoaded 0xE8A70, EDI id, EAX slot) sets the
  loaded-stage word and returns 1 (`eax = 1; esp += 4`) in place of the original body.
* **Ground:** `yoz_after_floor` (section 8.1). It is also the point where DOA2U's
  `StageWorkReset` would run, so stage SE scripts and per-fight state reset there.
* **Draw:** `yoz_draw_current` (DrawCurrentStage 0xE8590, EAX the work block) replays the
  original's prologue:
  * 0xE8500, the blend states (with their cache at 0x1EB068 / 0x1EB06C), the world matrix,
    0xBD5B0;
  * the draw params at 0x596AC4 / 0x5964A4, then 0x17B0B0;
  * the stage's own draw;
  * a tail call of 0xBD6D0, with EBX, ESI and `g_seh_ebp` restored first.
* **Lights, fog, fighter lights:** section 9. DOA2U's light rows have the same 20-dword
  layout. `LoadStageLights` copies them into the 0x58-byte descs, keeping desc dwords
  1 and 5. DOA2U's fog `{mode, alpha, r, g, b, start, end, density}` goes into
  0xA49780... and then `ApplyFog` 0x180300 runs.
* **The lighting model (2026-12-20).** Imported stages light as DOA2U does; DOA3's own
  stages keep DOA3's. The two games build the D3D lights the same way: the scene ambient
  is light 0's desc 2-4, and each light gives only its diffuse and specular. DOA2U's
  `CommitLights` 0x285EC0 zeroes each D3DLIGHT8's Ambient before `SetLight`, as DOA3's
  0x17FF60 does. So the 0.4 ambients in DOA2U's light rows, set even on lights that are
  off, are never drawn. Adding them washed Yozakura's trunk out to a flat grey-green
  (tried and reverted). The one difference was the fighters' set. DOA2U (0x116C30) takes
  the win-pose row only in the win pose. DOA3 also takes its close-up set whenever
  0xC59860 is 1 or 2, which happened during ordinary fights. So
  `d2s_fighter_lights_enter` puts one row into both of the proxy's slots: the win-pose
  row in DOA3's own win-pose test (0xBC8F5), the fight row otherwise. Genra's own set
  (0x2C7C98) is still DOA3's.
* **Texture types (2026-12-20).** A texture record's word 2 is its type. DOA2U's
  `SetupDrawObjectTextures` reads it through 0x7AFFC8, which has 22 types; DOA3's 0x17E410
  switches on 0-11 only. Both use the same ops for 0-11. A type past 11 makes DOA3 leave
  the stage as the previous material set it. The stage files never use one, but a stage's
  Init can set one with DOA2U's `SetObjectTextureType` 0x286540 (`d2s_fx_set_tex_type`).
  Yozakura's cherry trees get type 16, BLENDTEXTUREALPHAPM, on stage 1. 0x17E410 is
  overridden: on an imported stage, `d2s_tex_type_2u` gives types 12-21 DOA2U's rows. Before
  this, the second blossom layer (premultiplied) was multiplied by its alpha a second time.
  The trees came out grey, see-through and too dim to glow. Other callers of 0x286540:
  - Danger Zone's lamps: type 9, which DOA3 has (ported).
  - Burning Opera's particles: type 20, MODULATE(tex, TFACTOR). DOA2U sets TFACTOR per
    instance through 0x288690. Not ported: opera.c draws them lit, by alpha.
  - Island's palm shadows: type 1. Their render-to-texture is not ported.
  - Dragon Hill's upper area: a multi-tier stage, not ported.
* **Per frame:** `yoz_frame` (at `d3d4134_frame_done`) handles test screenshots and the
  autopilot.

### 11.3 Rendering notes learned the hard way

* **Order.** Opaque objects go through DOA3's 0x17D900, so they are drawn on the spot and
  the stage is down before the fighters and their shadows. Shadows land only where the
  stage wrote the stencil. Faded objects go through `DrawStageObject` 0x17DD20 into the
  frame's last list, which runs after the fighters' hair: only for what DOA2U draws there
  too. Everything else see-through goes through `d2s_draw_ex` with DOA2U's own flags, and
  DOA2U's effect slots through `d2s_extra_effect` (26.6d).
* **Camera.** For the frame, DOA3's camera setter (0x29E30) leaves the eye (0x59C5B4,
  0x5A27BC, 0x596AD8), the target (0x5A26C4, 0x591F58, 0x5964F4), the view at 0x598B30
  and the projection at 0x5A2680. These stand in for DOA2U's camera globals. DOA3's view
  is x = forward x up, mirrored against a textbook LookAtLH.
* **Fighters' visibility** for reflections and the like: `IsVisible` bytes at
  0x59CF58 + i * 0x68 + 0x52.
* **Stage space.** DOA2U's stage matrix is the world matrix, then (0, 1, 0)
  (`s_stage`).
* **Reflections (rule 0.1): DOA2U's method, through `d2s_mirror.c`.** DOA2U moves the
  camera. It does a LookAt from the eye mirrored about the plane y = h to the mirrored
  target, with the roll negated (ComputeStageMirrorCamera 0x279D60; the river pass
  0x278720 does the same). It renders into a target of the stage's own, then draws the
  surface with a shader that projects the target through that mirrored camera.
  * `d2s_mirror_begin` builds that view as M(h) * V * diag(1, -1, 1) of DOA3's frame view.
    That is the mirrored eye's LookAt, kept in DOA3's view conventions. The view stays a
    rotation, so nothing about winding or lighting changes.
  * `d2s_mirror_fighters` draws the fighters (DOA3's 0x181400 / 0x4AD60 / 0x180B80).
  * Draw the scene between `begin` and `end`, under the stage's lights.
  * Draw the surface with DOA2U's own states and shader, read from DOA2.xbe:
    * `d2s_mirror_floor_begin` / `d2s_mirror_object` / `d2s_mirror_floor_end` port
      0x27A760 / DrawEffectObject / 0x27AA70.
    * `d2s_mirror_water` ports 0x278720's water draw.
  * Reflection resolution scales mirror targets, as every offscreen buffer (section 29).
  * Check the surface's opacity against DOA2U's. In 3.1, a vertex-program draw with
    stage 0 only goes through the host's texture-stage approximation (two-stage programs
    get the guest's real combiners). For a sampled render target, that approximation
    uses the target's alpha (times diffuse) and **ignores TFACTOR**. Koku An's floor
    (alpha = target.a * TFACTOR 0.275) came out nearly opaque until its marker 0xAF also
    routed it through the guest's combiners. If DOA2U's surface takes its opacity from
    TFACTOR or another combiner input, route it the same way. To test, set the factor to
    0: if the surface still shows, the factor is not being applied.
  * **Marker 0xAF: rhw 1/o[0].w, T0 projective per pixel** (2026-12-10). The root of
    "the reflection warps and breaks when the camera is close to a vertex":
    * DOA2U's floor program (0x7AF4E0) writes o[0].xyz divided by w but **o[0].w = w**,
      not 1/w. Its epilogue (rcc + mad with c[-38] / c[-37]) is an older XDK's than
      DOA3's programs, which write 1/w. Probed with a log of the outputs: o[0].w equals
      T0's q (the view depth) at every vertex. Taken as rhw, the near-plane clipper
      rebuilt clip space with W = 1/w and broke every triangle that reached the camera,
      and perspective-correct interpolation came out inverted (the reason
      rollback.497's per-pixel attempt looked wrong). The vertex build now sets rhw =
      1/o[0].w for 0xAF draws.
    * The marker's bits (`nv2a_pgraph_state.h`): bit 0 `t0_screen` (the floor
      program, stage 0 2D-projective; implies bit 1), bit 1 `pos_w_clip` (o[0].w is
      w: rhw = 1/o[0].w, nothing else changes). 0xAF000000 clears both.
    * Stage 0 is 2D-projective: s, t stay undivided, q rides in T1's v (stage 1 is
      unused there; `OutputVertex` does not grow) through the clipper, and the
      combiner shader samples tc0 / tc1.y (`NV2ACombinerState.t0_proj` 1). Per vertex
      divided and drawn screen-linear (rhw 1), as before, is exact only for points on
      the mirror plane, and the floor's pieces sit off it.
    * When stage 1 is in use (the shimmer items' mask, `d2s_vsh_create_t1`), T1 is
      taken, so the shader divides by `SV_Position.w` instead (`t0_proj` 2). That is
      exact there because the shimmer's projection is the frame's own camera (q = w).
    * Instruction 12 clamps q at 0 behind the camera; that is DOA2U's own, and the
      clip in true clip space interpolates it as the hardware's would.
    * `DOA3_YOZTEST_CAM` works on Koku An too, for a test camera at the floor.
  * **Every lifted DOA2U vertex program has the old epilogue** (checked 2026-12-10).
    The three that exist, decoded with oPos's writes:

    | Program | oPos.w | Used by | Marker |
    |---|---|---|---|
    | Floor 0x7AF4E0 (14) | [3] dp4 c99 = w | Koku An, Opera, `d2s_fx_shimmer.c` (Aquarium, Safari, Cyclotron) | 0xAF000001, `d2s_mirror_floor_begin` |
    | Water 0x7AF0F0 (30) | [23] dp4 c99 = w | Yozakura, Safari, Shrine (`d2s_mirror_water`) | 0xAF000002 |
    | Ray House beams 0x73DF80 (17) | [9] dp4 c103 = w | Ray House `late_beams` (object 0x8A, the spot pools) | 0xAF000002 |

    The water's T0 is divided in the program (rcp at [4], q = 1), so it needs only
    bit 1. Probed on Yozakura: o[0].w ran 39 to 55, the view depth. Any program lifted
    from DOA2.xbe later needs the same check: decode it, and if oPos.w is written by a
    dp4 and the final `mad` writes xyz only, wrap its draws in 0xAF000002 /
    0xAF000000. DOA3's own programs (water 0x299F40 and the rest) write 1/w and need
    nothing.
    Verified: the Koku An floor (normal camera, 35 cm and 6 cm from it), the Yozakura
    river and the Ray House pools at the fight camera, with no crashes or shader
    errors. Not yet seen since the change: Safari and Shrine water, Opera's floor and
    the shimmer items (Aquarium, Safari, Cyclotron).
  * **Earlier: T0 divided per vertex, before the clip.** rollback.497
    (2026-12-10) tried to divide per pixel instead, to stop a surface that reaches the
    camera from tearing. It kept T0's q in a new `OutputVertex.q0` field and drew with
    rhw x q. It was reverted the same day, because it broke Koku An. The user reported
    the floor reflection, the snow and the lantern's flare. Koku An's fight screenshots,
    with and without the change, confirmed the reflection (no fighters in it) and the
    snow (streaks). Two faults, for whoever retries it:
    * `nv_draw_point_sprites` wraps `OutputVertex` in `PointVertex` with texcoords 2
      and 3 after it, drawn as FVF TEX4. A field added to `OutputVertex` moves them, and
      every point sprite (snow, sprays) samples garbage on unit 3. Add any new field
      outside the FVF prefix of every struct that embeds it, or keep it out of the struct.
    * rhw x q is perspective-correct only if the program's oPos.w is 1/w. That is not
      true of every lifted DOA2U floor shader.
  * DOA2U's D3D state caches sit 0x16A2F0 above DOA3's (`D3S()`), so its state writes
    port one for one. The deferred render states are the exception (another XDK):
    FOGENABLE, LIGHTING and SPECULARENABLE are DOA3's 0x1EB0B8 / 0x1EB0E0 / 0x1EB0E4.
  * Why not DOA3's water pass 0xE31E0? It mirrors the world under the real view
    (view * T(0, h) * S(1, -1, 1) * T(0, -h)). That flips the winding, and on this host
    the lit scene and the fighters drawn under it came out **black** (Koku An's floor,
    2026-12-08). Also, its water shader (0x299F40, 25 instructions) is not DOA2U's
    (0x7AF0F0, 30).
* **Post effects** DOA3 does not have are done host-side. Yozakura's glow is in
  `d3d/d3d8_post_glow.c`, requested from the guest with NOP marker 0xAE. The guest
  cannot do it: render targets are substituted only on stage 0, without combiners, and
  the frame being drawn cannot be sampled.
* **ZFUNC ALWAYS** decals: DOA3's render list keeps no depth function (still open).
* **Transparencies (rule 9).** For every translucent or alpha-tested material, take its
  states from DOA2U's code and data, not from a guess:
  * blend (SRCBLEND / DESTBLEND, BLENDOP), alpha test (ALPHAREF / ALPHAFUNC), z write,
    cull, TFACTOR and the combiner inputs that make the alpha (see the opacity note
    under Reflections);
  * the order: opaque first, then translucent, and DOA2U's late effects after the
    fighters (Order, above). A translucent object drawn on the spot through 0x17D900
    instead of the frame's last list can hide the fighters behind it or be hidden by
    them.

  * added glows ahead of the fighters' blended parts (core rule, 2026-12-20). DOA3
    draws the fighters through 0x17D900 too. Their blended materials (hair) go to the
    depth-sorted list, which the flush 0x180510 runs after hook 0 (0xC58A88), the stage
    list (0xC58A90) and hook 1 (0xC58A8C). A DOA2U glow drawn there under SRCALPHA /
    ONE, with its material's depth writes on, hides the hair behind it: "bald"
    fighters (Koku An's halos; its floor light 0x1F6 is marked too). The core turns depth
    writes off for any blended material drawn added (DESTBLEND ONE) there, as DOA3
    marks its own glows (material +8 high half 2): `d2s_draw_stage_object` (so
    `d2s_draw_opaque` and direct callers) marks the queued materials, and
    `d2s_draw_now` patches them for the one draw. An added draw needs no depth.
    Hooks 2-5 and the last list run after the sorted list and keep DOA2U's states.
    The log names each object once: `[D2S] added object 0x.. drawn ahead of the
    fighters' blended parts`.

  Look for parts that vanish, turn black or opaque, show hard edges where DOA2U's are
  soft, or flicker as the camera moves. `D2S_DBG_HALFA` (DOA3_YOZ_DEBUG) draws opaque
  objects at alpha 0.5, which helps to see what is behind what.

---

## 12. Props (trees, breakables, anything you hit)

DOA2U declares props through an interface by stage (0x6E3360 + id * 4; 0x6E3480 is a second system with the same layout, 23.6). DOA3 kept the system, but
as switches on the stage id that only Forest (0x30) fills:

* 0xE8DC0: count;
* 0xE8E60: the collider (EAX = output: base x, ground height, z, radius x +0x10,
  height +0x14, radius z +0x18; ECX = index);
* 0xE8F60: inactive;
* 0xE8FD0: impact (EAX = prop, ECX = fighter).

The fighter code that uses them:

* 0xDCCA0: aiming at a prop;
* 0xDCE30: the nearest prop;
* 0xDCED0 / 0xDDDF0: a hit and the push-out, wall type 0x18 on the prop stages and 0xB
  elsewhere;
* 0xA9BD0: thrown toward a wall;
* 0xA7990: the splat path, which calls the impact for the prop index at 0x9B2458.

Override the switches for your id (`yoz_prop_*`, around recomp_manual.c line 1038) and
port the stage's `OnPropImpact`. Read the collider values from DOA2.xbe.

The stage fills a `D2SProps` (count, collider, disabled, impact, `hit_react`), and the
core (`d2s_prop_*`) routes DOA3's calls to it. `hit_react` has bit i set when prop i
should take **Lost World's prop reaction** (0xA7990's Lost World case, the impact
handler 0x11AAE0, row 10) in place of the wall's ordinary splat
(`d2s_prop_reaction`, 8.5). This is a design choice, not DOA2U's data (0.1). Koku An
sets it for the snowman (prop 0). Yozakura's trees keep their own reaction
(`hit_react` 0).

---

## 13. Sound

### 13.1 The bank

* DOA3 and DOA2U share the `.wva` format: `{u32 count, u32 offsets[count]}`, then each wave
  as a 0x20-byte header (size, WAVEFORMATEX 0x69 Xbox ADPCM, loop start and end) followed
  by its data.
* An SE id's high byte picks the bank slot, and its low byte the wave. The stage slots
  (5 and 6) are keyed 0x4000, with buffers of 0x36000 bytes (`SE_BANK_MAX`). **The built
  bank must fit in that.**
* `build_se_bank` puts the stage's `env_XX.wva` first, as it is (0x4000 and up). It then
  appends the `game_se.wva` waves that DOA2U plays as footsteps on the stage. Those come
  from DOA2U's footstep tables (0x697A40 / 0x697970) for the surfaces the stage uses.
* DOA3 queues a stage's bank from `g_aiStageSoundBankFiles` 0x303B48, where the value is a
  loadfile.afs entry minus 0x406. Give the stage **its own unused dmy.bin entry** (Yozakura
  uses 27 = 0x421). Two stages cannot share one, for two reasons:
  * `FindQueuedAudioBank` 0x86A20 compares only the low byte, so the queue would take one
    stage's bank for the other's;
  * `yoz_load_file` maps that id to the T: name.
* `yoz_load_file`, before LoadFile 0x85C40, turns a load of that id into a stage slot's
  buffer (0x2D3E80[4] / [5]) into the T: name.

### 13.2 Ambience and stage SEs

DOA2U's stage SE scripts are ported as an interpreter in yozakura.c. Look for `se_*`,
`ExecuteStageSoundScriptRecord` 0x269EC0 and the 22 opcodes. For a new stage you need:

* its row in 0x7AD248 (enabled, record range, emitter range);
* its scripts and emitters, all read from DOA2.xbe;
* the stage code's direct SE calls. Yozakura's wall-splat thud is
  `Yozakura_PlayWallSplatSE` 0x1E6DA0. It is triggered by GroundSlamType 3 from DOA2U's
  AnimDef opcode 0x73, which DOA3's motions lack, so the port triggers on DOA3's own
  splat state (Player +0x40 turning 1).

Voices go through:

* `PlaySoundEffect3DById` 0xA5870, with the min distance at 0x946300;
* the channel's mB (+0x50) and SetVolume;
* `IsSoundEffectIdPlaying` 0xA63C0;
* the channel's DirectSound Stop.

Run the interpreter only on live frames, not in the pause. Reset it on the first live
frame after SetupFloorAndWalls.

**RandomPick (op 21, `HandleStageSoundScriptOpPickFromList` 0x26A690) is longer than its
length field.** The op's header says 2 dwords (op, count); the `count` picks follow
outside it, and the handler steps over them. Whatever walks a script (the loader
`se_tables_load`, `se_rec_em`, `se_op`) must skip the picks too. Until 2026-12-20 the
loader read the first pick (an emitter index, always >= 0x16) as an end opcode and cut
the script there. That cut 46 records: Miyama 139-140, Ray House 331-333, Safari
351-366, Great Wall 399-420 and Downtown 443-451. A cut record stops inside its first
untaken branch and never plays. Ray House's wall breaks lost their hit SE that way.
Tests: in test mode `[SE] emitter N SE 0x.... : plays` logs each play (d2s.c
`SE_PLAY_LOG`), and `[<stage>] SE record N triggered` logs each trigger.

Note: `PlayStageSE` 0x26A7B0 (DOA2U) was misnamed. It **stops** a stage SE and is now
`StopStageSE`.

### 13.3 Footsteps

* DOA3's `PlayFootstepSoundEffect` 0x99B30 (ECX fighter, AX type 1-6) is overridden for the
  id (`yoz_footstep`):
  * DOA3 types 1-4 map to DOA2U indexes 0-3;
  * type 6 is DOA2U's random walking step (index 4-6);
  * type 5 plays nothing.
* The surface comes from the stage's DOA2U surface function, ported, on **DOA2U's** floor
  values (the kept copy).
* Play the step like `PlayCharacterSoundEffect` 0x8EE60 does, but without the voice
  cooldown.
* Body falls: DOA2U's `PlayBodyFallSE` 0xE5AD0 reads rows of **6** by surface
  (`g_awBodyFallSECommon` 0x697AB0, by stage through the pointer table 0x697B50). DOA3's
  `PlayBodyFallSoundEffect` 0x99A40 reads rows of 5. The first five entries match DOA3's
  default. Entry 5 is a **second sound** that DOA3 lacks: snow (surface 8) plays game SE
  84. 0x99A40 is overridden: after DOA3's own sound, `d2s_body_fall` plays the
  surface's second sound (`doa2u_stage_fall_se`). `build_se_bank` adds those waves to
  the stage's bank.

### 13.4 Reverb

DOA2U's two rooms for the stage come from 0x6E3128 + bank * 8: the room, then the
slow-motion room. Copy them after DOA3's presets, then add a row to the relocated
`g_stage_rooms`. Without a row the voices get a neighbour's reverb. Yozakura got the
Stone Corridor.

**Translate every DOA2U room; don't copy it as it is.** The host's reverb
(`dsound_hle.c` `i3dl2_apply`) applies corrections fitted to hardware recordings of DOA3:
the tail 4.3× flDecayTime, lReverb +620 mB, lReflections -1100 mB (`DS_I3DL2_*` in
`dsound_hle.h`). The corrections belong to DOA3's DSP effects image (`dsstdfx.bin`, XDK
4134). DOA2U loads its own image, `d:\xtalkamp.bin` (0xFCD10), and wrote its rooms for
it. Both games' DSOUND turn a room into DSP gains the same way (DOA3 0x1F874E, DOA2U
0x36BD38), so the difference comes from the image. Copied as they are, DOA2U's rooms came
out far too wet:
* Koku An's walkway (room 47: 1.3 s, -124 mB) became a 5.6 s tail, 8 dB louder than
  DOA3's wettest stage room.
* DOA2U's slow-motion rooms (5 s, +1400 mB) hit EAX's 20 s cap at +20 dB.

`d2s.c` `doa2u_room` undoes the corrections on every DOA2U preset it copies, so each
plays at DOA2U's own values. Do the same for any other DOA2U sound setting that goes
through a host correction fitted to DOA3. Check each one before trusting it.

**Rooms that DOA2U picks in code.** Some stages switch rooms by area, and those are not
in the row:
* **The room.** Koku An's `ApplyKokuAnAreaReverb` 0x1EACB0 reads 0x74F060[SubStageID]:
  47 on the walkway, 48 in the courtyard. Set it in the stage's `area_rooms`.
* **The slow-motion room.** DOA2U's `GetStageSlowMotionReverbRoom` 0x14A140 picks it by
  SubStageID for stage 8 (108 / 109) and Koku An (121 / 122), and takes the row's
  otherwise. Set the stage's `area_slow`; `d2s_area_room` writes it into the row that
  DOA3's 0xE89A0 reads. DOA3's slow motion (0x8ABF0) calls SetI3DL2Listener directly
  and leaves `g_dwCurrentReverbRoom` alone, so the per-frame area-room call doesn't
  cancel it.

The `[I3DL2]` log line shows what reaches the host: the translated values, not
DOA2U's.

### 13.5 BGM and announcer

DOA3 picks its own track and announcer, except where a stage's DOA2U code picks its own
(`recomp/d2s_audio.c`, 2026-12-20). Today that is Ray House only: DOA2U's 0xC5440 /
0xC58B0 / 0xC8240 read the remix table 0x692C04 there, and 0xFBCC0 forces voice set 7.

* **Files.** DOA2U's `DOA2\bgm.afs` (68 ADX tracks, entry = BGM id) and `DOA2\voice.afs`
  (746 entries, a call id is 0x8000 + entry) come in with the DOA2U import (hash-checked,
  `DOA2U_BGM_*` / `DOA2U_VOICE_*` in doa2u_stage.h) to HDD\D_2U. Without them DOA3's play.
* **Mount.** The guest sees HDD\D_2U as `W:\` (kernel_path.c). After DOA3's CRI setup
  0x1C79F0 has mounted its partitions 1-3 (loadfile, bgm, voice), the override mounts
  `w:\bgm.afs` / `w:\voice.afs` as ADX partitions 4 / 5 with ADXF_LoadPartitionNw
  0x190EF0 and waits for ADXF_GetPtStat 0x190B00 to reach READEND (3). The read is the CRI
  file server's, in real time: the wait sleeps between polls (up to 10 s). CRI takes one
  partition load at a time ("multi-load partition"), so they go one after the other. Not
  under the netplay profile: the opens shift the guest's file handles, which netplay
  compares.
* **Redirect.** Every DOA3 song starts with ADXT_StartAfs(adxt, 2, track) (0x1C7440, the
  track from DOA3's fighter table 0x3034E0), every announcer call with
  ADXT_StartAfs(adxt, 3, entry) (0x1C70A0; entries 1-14, 13 a dummy). The override of
  0x191DD0 asks `d2s_audio_redirect`, which swaps in partition 4 / 5 and DOA2U's entry.
  * Music: DOA3's track t becomes the stage table's entry only for a fighter id whose
    track is t in both games (DOA3's 0x3034E0 and DOA2U's 0x692BE8; the ids are DOA2's)
    and whose stage entry is another file of another size. Everyone else keeps DOA3's
    theme.
  * Announcer: DOA3's entries 1-12 and 14 are DOA2U's 13 calls in the same order
    (getready, fight, ko, doubleko, timeup, draw, great, greatest, cappear, winner,
    youlose, gameover, congra); the set's ids are read from DOA2.xbe 0x6A7A3C[set].
  * Fight is left out: DOA2U's round start (FUN_000CD740) plays call 0 (getready)
    alone, and nothing plays call 1. Each set's getready clip already holds the whole
    "Get ready... Fight!" line (Ray House's voice.afs 404 and 405 are the same bytes).
    DOA3 plays getready (0x8001) and then fight (0x8002), each on its own ADXT handle.
    The 0x1C7920 override therefore drops 0x8002 (`d2s_audio_voice_dropped`) before it
    takes a handle; otherwise the line plays twice.
* A new stage with its own DOA2U music or announcer: add its rule to `stage_alt_bgm` /
  `stage_voice_set` in d2s_audio.c (and its table if not 0x692C04).
* Tests: `[DOA2U AUDIO]` log lines (the mounts; in test mode each redirect).

---

## 14. Dip switch, menus, netplay

* Since rollback.489 there is one switch for every imported stage, `DIP_2U_STAGES`
  (`Stages2U`), fixed off in the netplay table. A new stage adds no switch: `dip_on` in
  d2s.c reads that one. `DIP_2U_BLOOM` (`Bloom2U`, on by default) is the picture's only
  (29.2).
* `yoz_allowed()` turns the stage off in netplay sessions, their replays and under the
  title data redirect (`xbox_path_netplay_profile`, `xbox_path_title_redirect_on`).
  Every new stage needs the same guard.
* The id is never offered when the files are missing. `yoz_ready()` is 0, so the list
  hook does nothing.

---

## 15. Online (not done)

Both sides would need:

* the same files;
* the same conversion, which is deterministic given the same disc;
* the stage in the negotiated settings;
* every host-side state that affects the fight run deterministically under rollback.
  That covers stage SE scripts (sound only), the random numbers in stage effects
  (visual), and above all **anything that feeds the fight**: walls, floor, props.

The stage code would also have to be safe in hidden replay frames. The glow is already
skipped there. Leave the switch fixed off until that work is done.

---

## 16. Recomp conventions you will need

### 16.1 Overrides

1. Add `0x000XXXXX  <what and why> (file, rollback.N)` to `tools/recomp/overrides_3.1.txt`.
2. Write `void sub_000XXXXX(void)` in recomp_manual.c. It calls `sub_000XXXXX_gen()` for
   the cases you do not handle.
3. End every override with `if (g_fib_slice_due) xbox_fiber_timeslice();`, except tail-call
   cases such as DrawCurrentStage.
4. If `gen/recomp_probes.c` has a `P(xxxx, 0)` line for the function, **delete it**. The
   probes pass has already renamed the body to `_gen`.
5. Calling conventions:
   * guest registers are globals (`eax`, `ecx`, ...);
   * a guest call is `PUSH32(esp, 0); sub_X();`;
   * a hook that replaces a whole function must pop its return address (`esp += 4`)
     before returning;
   * stdcall callees pop their own arguments, so check each one in Ghidra.

### 16.2 Hand edits in gen code

* Tag every edit `/* rollback.N: ... */`. The gen files are big, so edit them with Edit,
  not with sed.
* A host function or global that a gen edit uses needs its prototype or `extern` **at the
  top of that gen file**.
* `tools/recomp/rollback_tasks.py` copies the generated bodies of the fight-task routines
  into a build file. If your edit is in one of them, add the prototype to **its header
  string** too, or that file fails to build. The 0xA7990 edits (`d2s_prop_reaction`)
  needed this.

### 16.3 Relocating a table

1. Allocate the copy at boot (`xbox_HeapAllocHigh`) and copy the original rows.
2. Make the address a global (`uint32_t g_x = <original>;`), then set it to the copy.
3. Replace **every** literal use in gen:
   * the base address;
   * any address inside the table (`base + field`), which the recompiler folds into
     constants;
   * the bound compares (`CMP_A(x, 0x4D)`) when the readers check one.

   Yozakura's took 48 sites for `g_sprite_rects`, 13 + 10 bounds for `g_stage_envs`, 9 for
   `g_stage_cams`, 10 for `g_i3dl2_rooms`, 4 for `g_stage_rows` and 2 for `g_stage_rooms`,
   spread over recomp_0001-0009.
4. Do the same in recomp_manual.c and wherever the old address is used.
5. Add the extern to the gen file tops and to rollback_tasks.py.
6. Before the boot code runs, the global still holds the original address, so everything
   keeps working when the stage is off.

To grow an already-relocated table for a second stage, change the allocation size and
the rows written. Do not relocate it again.

### 16.4 Guest memory

* `MEM8/16/32`, `MEMF`, `XBOX_PTR(a)` (a host pointer).
* `xbox_HeapAllocHigh` for data. `xbox_HeapAlloc` (the low heap) for anything the GPU
  reads, below 0x04000000.
* Keep big lists (render lists, work areas) allocated once at boot.

---

## 17. Testing

1. **Boot log.** Check the stage's lines: files found in the archive, tables read, T:
   names, relocated tables, "converted" for the xpr / dat / bank on first open, and the
   wall and floor counts.
2. **Stage Select** (`DOA3_YOZTEST_MODE=7`): name, preview, flyby, no freeze.
3. **A scripted fight** (`DOA3_YOZAKURA_STORY=1`, generalised): it loads, the screenshots
   look right, footsteps log their surfaces, the ambience plays, and the frame rate holds.
4. **A reference run** on a DOA3 stage (`DOA3_YOZTEST_STAGE=0`) to compare against.
5. **By hand** (the user):
   * walls everywhere: full, low and no-splat walls;
   * the floor everywhere: no splats in the open, no damage floor at the edges;
   * props;
   * sound;
   * Versus, Sparring and Watch;
   * the dip switch off: the row is gone;
   * Remove import: the stage is off and nothing crashes.
6. **Against DOA2U itself.** Run the same spots in DOA2U, or in its recomp, and compare
   what happens there.

---

## 18. Pitfalls already met

* **Every guest call needs its return address pushed** (`PUSH32(esp, 0); sub_X();`), even
  one with no arguments. The callee's RET pops it. Without the push, the guest stack
  climbs 4 bytes a call and never comes back. `d2s_apply_fog` called ApplyFog 0x180300
  bare (rollback.494). The Aquarium changes fog three times a frame, so its stack climbed
  12 bytes a frame onto the high heap above it: the shimmer's texture header. SetTexture
  then took a stack word for the texture (0xFFF80000), freed it into the guest heap, and
  RtlAllocateHeap (0x18E2DE) later spun on the broken free list. The symptoms were a hang
  some seconds into the fight, garbage "binding resolved to no texture" lines, and a
  broken shimmer. To find one: log the guest `esp` between steps of a frame. It must not
  change.
* `LoadFile` 0x85C40 takes the file id in **EAX**, not on the stack.
* **DOA2U float returns in XMM0.** Ghidra's DOA2.xbe decompile can drop them. A function
  that "returns void" or "has no effect", or a value that seems to come from the wrong
  call, may be an SSE return. Check the disassembly for `MOVSS [ESP+n],XMM0` after the
  CALL, and map the stack slots to the draws. Example: Cyclotron's gold aura uses
  0x238310's alpha, which the decompile hid. Reading it from 0x238220 inverted the rule
  (CYCLOTRON_PORT.md, rollback.492).
* **A fog flash written with `d2s_apply_fog` in the draw is lost.** DOA3's SetStageFog
  (0xBD830, `d2s_stage_fog`) runs after the stage draw and puts the row (or the row's
  `.fog` hook) back. Use `d2s_fog_override`, or a `.fog` hook in the stage's `k_g` row.
  Cyclotron's darkening never showed until rollback.493.
* **An inline (DrawVerticesUP) 3D draw that shows nothing.** Check what the host does
  with it before checking the port (26.3, 26.6). The host transforms only points, lines
  and, since rollback.493, triangles. It draws texture x diffuse with the texture's
  alpha, whatever TFACTOR or the alpha op say. Draw a white or green debug colour with
  depth testing off first: if even that is missing, the vertices are not reaching the
  screen where you expect. Cyclotron's lightning took a dozen runs. The bolts the stage
  draws on its own looked like the missing ones and hid the test.
* Reflections drawn through DOA3's water pass 0xE31E0, which mirrors the world, not the
  camera: the reflected scene and fighters came out black. Use DOA2U's method
  (`d2s_mirror.c`, 11.3).
* Overriding a function that has a `P(xxxx, 0)` probe line without deleting that line.
* A gen edit calling a host function without its prototype in rollback_tasks.py's header
  string.
* Texels above 64 MB (the high heap, or the top of the low heap) draw blank.
* A per-stage table read past 0x4D (Stage Select cameras, reverb rooms, sound banks) gives
  garbage instead of an error. Look for every such table (section 9).
* DOA2U and DOA3 dat numbers mean different things (section 8). One example: DOA2U's
  paving value 8 splatted fighters in DOA3.
* DOA2U's ground height has a `+ 1.0`.
* Python heredocs sent through the Bash tool can lose a level of backslashes, which broke
  C `\n` escapes. Write C with the Write and Edit tools.
* The Ghidra server rejects names without Hungarian prefixes, and float arrays need
  `g_fl...` through `set_global`.
* DOA3's close splat (0x2D3CA8) pre-empts the wall's own reaction for standing fighters
  within 2.5.
* `IsFullWallSplatType` and `StartWallSplatReactions` have per-stage branches keyed on
  DOA3 ids that may match your stage's behaviour or contradict it.
* A stage transition is not the wall hit. Both games start a stage fall only when all nine
  skeleton probes are over the danger floor (Player +0x51 = 0xF, DetectStageFall 0xA77B0).
  Leave that decision to DOA3 and hook only the tier switch (Koku An: 0xA8510). Koku An's
  first port switched at the wall and was wrong.
* In DOA3, FallingState (0x9B26BC) is set on both fighters at a tier switch. A test that
  means DOA2U's InStageFall must read Player +0x50 alone.
* A wall that breaks must take the converted equivalent of DOA2U's new type (Koku An's
  doors: DOA2U 0x16 = DOA3 0xE, open space). A no-splat wall (8) kept them solid.
* DOA3's gen still tests DOA2U stage ids (0x13 in four functions). In DOA3 those branches
  are dead, but they mark where DOA2U's rule was (11.1). One of them can be brought back
  to life by running the function with the bank set to that id, as Koku An does for
  0xA2AF0.
* A rule that needs a fall state (DOA2U's near-wall band) runs only after DOA3's
  fall-state gate 0xA8240 passes, the same gate DOA2U has. Scripted fights rarely reach
  it, so test it by hand.
* DOA2U's reverb rooms copied as they were sounded far too echoey. The host's reverb
  corrections were fitted to DOA3's effects image; DOA2U's rooms need them undone
  (13.4).
* Floor values mapped for one behaviour only (footsteps) left Koku An's courtyard half
  non-slippery. Check every behaviour a DOA2U value has (8.3).
* High walls that only stop throws and holds (roof beams, eaves) are not in the dat. They
  are DOA2U's move-dependent boundaries (8.6, branch 4); an autopilot fight rarely
  triggers them, so test them by sweep and by hand.
* The system cmake can't create VS 18's generator. Build with the cmake.exe bundled in
  Visual Studio (`Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin`).

---

## 19. Ghidra and documentation

Reporting to Ghidra is a rule (rule 5), not an extra. Write back to both projects as each
finding is made, in the same session:

* every DOA2U function you read, with a name and a plate. This includes each function in
  the effect inventory (11.1);
* every DOA2U table the port reads from DOA2.xbe, with its layout;
* every DOA3 function or table you hook, override, edit or relocate, with a plate that
  says what the port does there and in which file;
* every difference between the two games (formats, opcodes, value meanings), in a plate
  on both sides that names the counterpart's address;
* typed globals through `set_global`.

Save with `save_all_programs` after each batch. Keep the port document's Status table current, add the
stage to this guide's table (3.2), and note every new pitfall in section 18.

Already in Ghidra:

* DOA2U:
  * `SetupFloorAndWalls` 0x143B10 has a plate listing the per-stage ground setup functions;
  * `SetupGround_Yozakura` 0x140FA0;
  * `GameFileList` 0x69F120 has its layout in a plate.
* Both projects: the wall and floor functions of section 8, named.

---

## 20. Checklist

```
[ ] Stage chosen; single-area? archive (datahdd / datadvd), entries, ground setup function
[ ] Its DOA2U code read and named in Ghidra (Init / UpdateAndDraw / Lifecycle, props, SE, footsteps)
[ ] Effect inventory made (11.1) and copied into the port document's Status table
[ ] Yozakura code generalised (descriptor, dispatcher) - once
[ ] DOA3 id from 0x4E-0x5D (not 0x58), its own dmy.bin sound bank value, select row, sprites
[ ] T: names (3), file table row, archive lookup
[ ] XPR converts; objects draw in place
[ ] dat: sections understood; LNK written; fits the 1 MB dat region (guide 5)
[ ] Ground block replayed from its setup function; checked against the dat
[ ] Floor values mapped (dump, method) for every behaviour (slip 5 / 6 / 9 -> DOA3 6);
    DOA2U's copy kept for footsteps
[ ] Wall types mapped; height-checked walls cut at 1.2 (fall-over ones with RAIL, 8.4); IsFullWallSplatType default checked
[ ] Low walls left to DOA3 (close splat, then bend over, 0.1); hit_react set for props that
    take Lost World's reaction
[ ] Interaction survey (11.1): DOA2U gen grepped for stage reads, DOA3 gen for dead DOA2U id
    tests; each rule shared (d2s_*), stage-own, or left out by decision (0.1)
[ ] d2s_secondary answers for the id if DOA2U's 0x101C00 lists it
[ ] Body-fall second sounds (13.3) for the stage's surfaces
[ ] Move-dependent boundaries (8.6, branch 4): the stage's sets in move_bounds_src, swept
[ ] Danger zones (rule 7, 8.6): its case in QueryStageBoundaryAndDangerWalls ported, its own
    hazard code ported, every one checked by hand against DOA2U (damage, reaction, SE, replay)
[ ] Replays (rule 10, section 28): DOA2U's replay sync for the stage read in Ghidra and
    ported into a `replay` hook; breakables, props, area changes, surface state and sounds
    shown as they were at each replayed frame; the stage's Init safe at the replay's start;
    checked in game over a round that breaks something (inside and before the replay's
    window) and changes area, with the replay slowed and rewound
[ ] Stage Select: row, list hook, name / preview art, flyby scripts + g_stage_cams entry
[ ] Stage Select scroll matches DOA2U's (rule 8, 10.4): scripts, timing, no fading of
    transparent objects, effects only as DOA2U's scroll runs them; compared shot by shot
[ ] Category (singles / Tag) set; the stage in each of its lists, cursor and carousel right (rule 8)
[ ] Random on Stage Select can pick it, in its category's list(s) (rule 8, 10.6)
[ ] Automatic picks (Arcade / Story, Survival, Time Attack, Team, Watch, CPU) include it;
    each pick path seen in a run and listed in the port document (rule 8, 10.6)
[ ] Reverb rooms + g_stage_rooms row; rooms translated (doa2u_room, 13.4); area rooms and
    area slow-motion rooms if DOA2U picks them in code (0x14A140, the stage's own code)
[ ] Lights, fog, fighter lights (proxy), draw params
[ ] Reflections by DOA2U's method (d2s_mirror.c, 0.1 / 11.3): its own target,
    DOA2U's surface shader from DOA2.xbe, fighters as DOA2U's
    flags say
[ ] Offscreen buffers and screen passes sized by `d3d8_OffscreenScaledSize` (29.1); bloom with
    DOA2U's values through `d2s_fx_glow`, on and off with its dip switch (29.2); both noted
    in the port document
[ ] Load hook, draw hook, the stage's update / draw ported
[ ] EVERY inventoried effect implemented and seen in a fight (cutscene-only ones listed with reasons)
[ ] Transparencies render correctly (rule 9, 11.3): blend / alpha test / z write and draw
    order from DOA2U, compared from the same camera; nothing missing, black or mis-sorted
[ ] Every see-through draw carries DOA2U's DrawObjectEx flags (`d2s_draw_ex`), every effect slot
    is a `d2s_extra_effect`, nothing is queued from the `late` hook (26.6d). Checked with
    Christie's hair in front of glass, water, glows and beams
[ ] No state left behind: a stage change in both directions with `DOA3_YOZTEST_STATES=1`, a second
    fight on the same copy (26.7b)
[ ] Every effect matches DOA2U 1:1 (0.1): DOA2U's values unchanged, opacity and colour
    checked against DOA2U, any difference fixed in the port or host, not by retuning
[ ] Props (count, collider, impact, wall type)
[ ] Sound bank (fits 0x36000), env table entry + bound, LoadFile redirect
[ ] SE scripts / emitters; stage SE calls; footsteps surface function
[ ] Dip switch, netplay fixed off, yoz_allowed-style guard
[ ] Scripted runs + reference run; user hand test
[ ] Ghidra: every finding written back to BOTH projects as it was made, and saved
[ ] Port doc + Status table; this guide's table updated
```

---

## 21. Open questions

* The raised and other ground (DOA2U `Ground::OtherData`): how DOA3 models a second floor
  level, if it does, and how to hand Yozakura's bridge to it.
* Multi-area stages: DOA2U's area transitions against DOA3's multi-tier code.
* `IsWallTallEnough` 0x106360 for imported stages.
* DOA3's counterpart of `QueryStageBoundaryAndDangerWalls` 0x105380 is 0xAA8C0. Type
  0x19 (fall edges) is done per stage. Type 0x11 (the move-dependent boundaries) goes to
  DOA3's type 9 rule (8.6); a stage that picks sets by DOA2U's match level takes the
  group for levels 2 / 3.
* BGM, the world-map place. (Story, Survival, Random and the other automatic picks are
  required: rule 8, 10.5-6. Correct stage state in replays is required: rule 10.)
* The ZFUNC ALWAYS ground decals.
* DOA2U's reverb on hardware. The translation in 13.4 assumes that DOA2U's image plays
  its rooms at their own values. A capture like the Cmp ones (Ayane's taunt on Koku An's
  walkway, in DOA2U on a console) would confirm it or give DOA2U's own correction.
* Netplay (section 15).

---

## 22. The shared core after rollback.486: how to fill your stage file

The shared-core pass registered nine more stages. Each has a slot, a converter row, a
Stage Select row, a dip switch and a skeleton file whose `boot` returns 0. **A stage whose
`boot` returns 0 is invisible**: not named in the T: table, not listed, never loaded. Turn
it on by making `boot` return 1 once the stage draws.

### 22.1 Ids, rows and files

| Stage (DOA2U id) | DOA3 id | Index | Select row | dmy.bin bank | Lists | Files (T:) | File |
|---|---|---|---|---|---|---|---|
| Yozakura (0x30) | 0x58 | `D2S_YOZAKURA` 0 | 0x0F | 27 | singles | NC | yozakura.c (`yoz_`) |
| Koku An (0x13) | 0x57 | `D2S_KOKUAN` 1 | 0x10 | 30 | singles | NK | kokuan.c (`nk_`) |
| Aquarium (0x36) | 0x4E | `D2S_AQUARIUM` 2 | 0x11 | 31 | Tag | SEA | aquarium.c (`aq_`) |
| Biolab (0x18) | 0x4F | `D2S_BIOLAB` 3 | 0x12 | 32 | singles | BL | biolab.c (`bl_`) |
| Burai Zenin (0x29) | 0x50 | `D2S_BURAIZENIN` 4 | 0x13 | 33 | singles | TE | buraizenin.c (`bz_`) |
| Cyclotron (0x38) | 0x51 | `D2S_CYCLOTRON` 5 | 0x14 | 34 | both | SP | cyclotron.c (`cy_`) |
| Danger Zone (0x09) | 0x52 | `D2S_DANGERZONE` 6 | 0x15 | 35 | both | DS1 (bank DS) | dangerzone.c (`dz_`) |
| Downtown (0x37) | 0x53 | `D2S_DOWNTOWN` 7 | 0x16 | 36 | both | DT | downtown.c (`dt_`) |
| Island (0x31) | 0x54 | `D2S_ISLAND` 8 | 0x17 | 37 | singles | BC | island.c (`isl_`) |
| Miyama dark (0x12) | 0x55 | `D2S_MIYAMA` 9 | 0x18 | 38 | both | MI | miyama.c (`mi_`) |
| Ray House (0x33) | 0x56 | `D2S_RAYHOUSE` 10 | 0x19 | 39 | both | LT | rayhouse.c (`rh_`) |
| Shrine (0x32) | 0x59 | `D2S_SHRINE` 11 | 0x1A | 40 | singles | FC | shrine.c (`shr_`) |
| Safari (0x34) | 0x5A | `D2S_SAFARI` 12 | 0x1B | 41 | singles | SV | safari.c (`sf_`) |
| Prairie (0x1F) | 0x5B | `D2S_PRAIRIE` 13 | 0x1C | 42 | singles | PR | prairie.c (`pr_`) |
| Great Wall (0x35) | 0x5C | `D2S_GREATWALL` 14 | 0x1D | 43 | singles | LC | greatwall.c (`gw_`) |
| Suspension Bridge (0x39) | 0x5D | `D2S_SUSPBRIDGE` 15 | 0x1E | 44 | singles | SB | suspbridge.c (`sb_`) |
| Crimson top (0x08) | 0x5E | `D2S_CRIMSON` 16 | 0x1F | 45 | singles | KL1 (bank KL) | crimson.c (`cr_`) |
| Crimson lower (0x21) | 0x5F | `D2S_CRIMSON_LOWER` 17 | 0x20 | 46 | none | KL2 | crimson.c (`cr2_`) |
| Demon's Church upper (0x0C) | 0x60 | `D2S_DEMONSCHURCH` 18 | 0x21 | 47 | singles | SN | demonschurch.c (`dc_`) |
| Demon's Church lower (0x0D) | 0x61 | `D2S_DEMONSCHURCH_LOWER` 19 | 0x22 | 48 | none | SN2 (datadvd.afs) | demonschurch.c (`dc2_`) |
| Dragon Hill upper (0x15) | 0x62 | `D2S_DRAGONHILL` 20 | 0x23 | 49 | singles | PO | dragonhill.c (`dh_`) |
| Dragon Hill lower (0x1E) | 0x63 | `D2S_DRAGONHILL_LOWER` 21 | 0x24 | 50 | none | PO2 (datadvd.afs) | dragonhill.c (`dh2_`) |
| White Storm upper (0x00) | 0x64 | `D2S_WHITESTORM` 22 | 0x25 | 51 | singles | GL1 (bank GL) | whitestorm.c (`ws_`) |
| White Storm lower (0x03) | 0x65 | `D2S_WHITESTORM_LOWER` 23 | 0x26 | 52 | none | GL2 (datadvd.afs) | whitestorm.c (`ws2_`) |
| Burning Opera (0x0A) | 0x66 | `D2S_OPERA_BURNING` 24 | 0x27 | 53 | singles | OH | opera.c (`op_`) |
| Opera (0x0B) | 0x67 | `D2S_OPERA_PLAIN` 25 | 0x28 | 54 | singles (its own row until the variants work) | OH2 (datadvd.afs) | opera.c (`op2_`) |
| Aerial Gardens day upper (0x0F) | 0x68 | `D2S_AERIAL_DAY` 26 | 0x29 | 55 | singles | AG1D (bank AG) | aerialgardens.c (`ag_`) |
| Aerial Gardens day lower (0x10) | 0x69 | `D2S_AERIAL_DAY_LOWER` 27 | 0x2A | 56 | none | AG2 | aerialgardens.c (`ag2_`) |
| Aerial Gardens night upper (0x01) | 0x6A | `D2S_AERIAL_NIGHT` 28 | 0x2B | 57 | singles (its own row until the variants work) | AG1N | aerialgardens.c (`agn_`) |
| Aerial Gardens night lower (0x1A) | 0x6B | `D2S_AERIAL_NIGHT_LOWER` 29 | 0x2C | 58 | none | AG2N | aerialgardens.c (`agn2_`) |

**Registration pass of 2026-12-09 (rollback.488).** The 19 rows from Shrine down were
registered as skeletons (boot returning 0) for the per-stage ports, each stage agent owning
its own `k_stage` / `k_g` rows. "none" is `D2S_LIST_NONE` (0x80): a tier pair's lower
stage. Every row had a dip switch of its stage at first (one switch since rollback.489,
below). The same
pass made ids past 0x5D loadable: `g_awStageFileIDsHigh` is relocated by `d2s_names_init`
to `g_file_ids_high` with rows up to 0x7F (new rows a copy of dmy.bin row 0x4E), read by
gen hand edits at 0x84227, 0x8613C and 0x8614A; and the Stage Select list may hold 48
positions (`d2s_stage_list`, `doa3_stage_initial_cursor`). The bank values 40-58 are not
checked against loadfile.afs either: check `stage_envs`' log on the first boot.

**Every stage selectable (rollback.489; the user, 2026-12-09: "have one dipswitch for the
2U stages instead of several and let all of them be selected, complete or incomplete").**

* **One switch.** `DIP_2U_STAGES`, ini key `Stages2U` ("Add DOA2U's stages to the stage
  lists"), replaces the per-stage switches and is fixed off in netplay. `dip_load` migrates
  old ini files: with no `Stages2U` key, the switch is on if any old key (`Yozakura2U` ...
  `AerialGardens2U`) was on.
* **No gate.** `d2s_names_init` registers every stage whose `doa2u_stage_ready` holds and
  whose `boot` returns 1. The multi-tier stages' half-done files are served as they are
  (none of them is finished or reviewed; re-read each stage's doc and file before going
  on).
* **Stages with no port yet** (Prairie, White Storm, Crimson, Aerial Gardens night)
  return 1 from `boot` and draw through `d2s_draw_fallback` (d2s.c): every object of the
  slot's xpr, opaque, in place, under the fighter camera. No effects, no transitions.
* **Every converter row is filled.** The last six (Prairie, Great Wall, White Storm x2,
  Opera x2) went in with the setup lengths read from Ghidra (each setup ends in its only
  RET) and were replayed offline against DOA2.xbe: all 22 grounds give their full blocks.
  Great Wall's area 8 raised ground (Ground::OtherData) has no converter slot left
  (`D2S_AREAS` 9); greatwall.c reads it host-side. White Storm's ledge has no walls
  (`ground_out` allocates for at least one).
* **Lower tiers stay unlisted** (`D2S_LIST_NONE`): DOA2U reaches them only by falling,
  which waits for the multi-tier work. Opera plain (0x67) and Aerial Gardens night (0x6A)
  are listed as stages of their own, since the core's other-id variants (`s_var_ids`) are
  stored but not yet consumed.

* **Lists** follow DOA2U's spans: singles rows 0-20, Tag rows 16-20 (0x09, 0x38, 0x37,
  0x33, 0x36). Aquarium is Tag only in DOA2U. Miyama has no DOA2U row; "both" is the
  coordinator's pick (the user may change it). The Tag list is built inline in 0xD8470
  (`loc_000D84AF`), where a gen hand edit calls `d2s_stage_list` too.
* **The dmy.bin bank values 31-39** (loadfile.afs entries 0x425-0x42D) were not checked
  against loadfile.afs in this pass (the disc files were not mounted). At boot
  `stage_envs` logs any clash with a DOA3 stage's value (the low byte is what
  `FindQueuedAudioBank` compares). Check the log the first time a new stage boots.
* **Dip switch**: one, `Stages2U` (`DIP_2U_STAGES`, rollback.489), off in netplay.
* **Stage Select variant array.** 0x9B79C0 + position holds 16 bytes, so positions 16+
  (the third imported singles stage on) read the player blocks. The readers take variant
  0 there (gen hand edits at 0xD267B, 0xD2862, 0xD28D2, 0xD586D, 0xD79C5) and the
  variant arrows 0xD83B0 do nothing there (override). Imported rows have no variants.
  Opera's variant group {0x0A, 0x0B} and Aerial Gardens night need a real relocation
  (24.6).

### 22.2 Id budget past 0x5D

0x4E-0x5D minus 0x57 / 0x58 gave exactly the nine. About 20 more stages need ids past
0x5D. What changes there:

* `g_awStageFileIDsHigh` 0x3027F8 has rows 0x32-0x5D only: relocate it (its readers:
  `LoadStageFiles` 0x86120, the preload 0x840D0) with room for the new ids. **Done in
  rollback.488** (`g_file_ids_high`, rows to 0x7F; 22.1).
* `g_abStageTierPartner` 0x2FF818 (0x4E bytes) is read **out of range for every imported
  id already** (23 gen sites: recomp_0001 x20, recomp_0002 116677, recomp_0006 x2; bounds
  at 0x76E1B / 0x77039). Its bytes past the end are 0x4E -> 0, 0x4F -> 0, 0x50 -> 0, 0x51
  -> 1 ... 0x59 -> 9, 0x5A -> 0, 0x5B -> 0x0E, 0x5C -> 0x0A, 0x5D -> 0x0B, which makes
  `AssignStageToSlots` load a partner stage (TST) for some imported ids. Relocate it with
  0 for every single-tier imported id and the partner id for two-tier pairs (24.2). Not
  done in this pass, to keep Koku An's behaviour unchanged; it is the first step of the
  two-tier work.
* Keep ids below 0x80: several readers sign-extend the id byte.
* The tables of section 9 (lights, fog, rooms, banks, cameras) are relocated already and
  cover any id < 0x100 (`STAGE_ENVS_N`).
* Select rows: `ROWS_DOA3 + D2S_COUNT` rows are allocated; rows past 0x0E have no
  variants (22.1).

### 22.3 The two tables

**doa2u_stage.c `k_stage`** (one `StageDef` per stage, host side):

* `info` {tag, doa3_id, doa2u_id, T: names, areas}: `areas` is DOA2U's SubStageID count.
* `afs_xpr` / `afs_dat` / `afs_env`: datahdd.afs names. The env bank actually served is
  the one DOA2U loads: `g_awStageEnvBankFileIds` 0x693D90 (u16 file id by stage id, entry
  = id - 974); the name only checks it.
* `area[D2S_AREAS]` {setup VA, length, block (0 `Ground::Data`, 1 `OtherData`), dat
  section and sub-entry of the ground table, wall map, floor map}. The setup is replayed
  by `doa2u_xbe_replay`'s decoder (MOVSS loads / stores, XORPS, MOV r32 / [m] imm32,
  MOV [moffs32],EAX, MOV [m],r32, MOV r32,[m], XOR r,r); use the Ghidra body's length.
  A second ground the stage does not switch to as an area (Yozakura's, Biolab's) still
  goes in `area[1]`.
* `out_n` / `out_src[D2S_SECTIONS]` (24): the converted dat's LNK sections, each a DOA2U
  section (>= 0) or area -1 - k's ground. Keep DOA2U's numbering where you can (Island's
  ground is section 1: `{ 0, -1, 2 }`).
* `nsurf` / `surf`: DOA2U's footstep surfaces the stage uses.
* The converted dat must fit the slot's 0x100000 (checked).
* `doa2u_stage_wall_type2u(s, area, x, z, max_d, &d)`: DOA2U's own type of the nearest
  wall (before mapping or cutting), for rules on types DOA3 has no counterpart of.
* `doa2u_xbe_replay(va, len, store, ctx)`: replays a DOA2.xbe static initialiser and hands
  you each dword it stores (Biolab's tables).

**d2s.c `k_g`** (one `GuestStage` per stage, guest side):

| Field | What | Notes |
|---|---|---|
| `row`, `env` | select row, dmy.bin bank value | 22.1 |
| `splat_rec` | DOA2U's splat SE record, -1 none | triggered on DOA3's +0x40 turning 1 |
| `area_rooms`, `area_slow` | reverb rooms by area | 13.4 |
| `boot` | tables and allocations; **0 keeps the stage off** | at d2s_names_init |
| `draw(live)` | the stage's frame in DrawCurrentStage | `live`: a frame that moves the stage on |
| `surface(x, z)` | DOA2U's footstep surface | from `doa2u_stage_floor_type` |
| `fog`, `fighter_lights`, `props`, `late` | as Koku An's | 11-12 |
| `lists` | `D2S_LIST_SINGLES` / `_TAG` / `_BOTH` | 0 = singles |
| `splat_pick(f)` | the splat record for fighter f's splat, -1 none | several splat records (Aquarium); NULL: `splat_rec` |
| `event(f, kind, wall2u)` | DOA2U's stage event (`FUN_0014A380` from 0x107B60) | below |
| `head_hit(f)` | DOA2U's head-hit hook 0x14A490 | below |
| `replay(bytes, play)` | `D2S_REPLAY_BYTES` (32) of the stage's state per replay frame | below |
| `height(x, z, &y)` | the stage's own SampleHeight (0xDBE20) | must not call `d2s_ground_height` |

* **`event`** is called once on each of DOA3's state edges, on live fight frames only
  (not replays, reels or the pause): `D2S_EV_SLAM_GROUND | type << 8` (GroundSlamType
  +0x62 became 1 or 4), `D2S_EV_SLAM_WALL` (became 2), `D2S_EV_SPLAT` (WallSplatState
  +0x40 became 1), `D2S_EV_OVER_WALL` (became 4), `D2S_EV_WALL_THROW | value << 8`
  (0x9B2898 set). `wall2u` is DOA2U's type of the wall nearest the fighter within 1.5,
  -1 none. Apply 0x107B60's own conditions in the stage (Downtown: slam 1/4; Biolab:
  splat on 0x1F / 0x20 with no prop, slam 2 near 0x14 / 0x15 / 0x26 ...). Per the user's
  rule (0.1) the reaction itself stays DOA3's; the event is for the stage's own effects
  (Biolab's glass, Downtown's panels, Miyama's chain).
  The slam type is `d2s_slam_type(f)`, not +0x62 alone (2026-12-20). DOA2U sets
  GroundSlamType from AnimDef opcodes (0x06 / 0x17 / 0x73 / 0x88 -> 1 / 2 / 3 / 4;
  argument counts at 0x69DB80). DOA3 kept 0x06 and 0x17 and dropped 0x73 and 0x88.
  Throws carry 0x06 in both games. A heavy strike's slam is 0x88, in 11 common
  reactions (anime_cm.bin) where the body hits the floor. DOA3 has the same 11 ids with
  its 0x1F(1) where the 0x88 was, so on DOA3 +0x62 stayed 0 under strikes (Downtown's
  floor broke under throws only). `d2s_slam_type` returns +0x62, or 4 while the
  fighter's AnimDef (Player +0x2C) is one of the 11 and its read pointer (0x5CC77C) is
  past that 0x1F(1). A stage's own poll reads it too.
* **`head_hit`**: `d2s_head_hit(f)` asks the stage. Its hook site (DOA3's counterpart of
  the call in `UpdateHitStates` 0x116030) is not placed yet: the first stage that needs
  it (Island, Crimson) places it and records the address here.
* **`replay`**: `d2s_replay_save` runs in `d2s_draw_current`, once a live frame after the
  stage's update (2026-12-22; it used to hang on 0x104090, which is Lorelei's own writer, so it
  never ran: see 28), and `d2s_replay_load` after `ReplayPlayFrame` 0x99D00. The stage's
  bytes are kept host-side by the record's address. Save whatever the stage needs to look
  right in the replay (broken parts, area, prop state) and restore it on play. `d2s_replay()`
  / `d2s_live_fight()` tell the stage which it is in. Read section 28 before writing one.
* **Sounds**: `d2s_se_trigger(rec, pos)` takes a NULL pos (the emitter stays where it is)
  and does nothing during the replay. The interpreter takes 64 records and 192 emitters
  a stage; view-space emitters (+0x35) are placed through the inverse view each frame; an
  emitter of another bank stays silent (logged). The stage SE buffers 0x2D3E80[4] / [5]
  are 0xC0000 bytes each (low heap) since rollback.486; every bank of the nine fits.
* **Danger and fall groups**: `d2s_danger_stage` / `d2s_fall_over_stage` (0.2) need no
  stage code; map the stage's danger walls to 0xC.
* **Move boundaries**: add the stage's case to `move_bounds_src` (Burai Zenin 0x440C50,
  Aquarium 0x440C38, Downtown 0x440CD8 and White Storm lower 0x440B78 are in; Biolab's
  only set is match level 1, so none).

### 22.4 What the converter gave for the nine (host test, 2026-12-08)

Every ground replays (Yozakura's and Koku An's identically to the old decoder), every
dat and xpr converts, every bank builds, every stage has its select art:

| Stage | Grounds | Walls (cut) | dat | bank |
|---|---|---|---|---|
| Aquarium | 163 x 163, cell 0.25 | 65 | 320,928 | 93,172 |
| Biolab | 191 x 205 + other 81 x 87 | 169 (31) + 69 | 104,560 | 656,472 |
| Burai Zenin | 290 x 254, cell 0.175 | 162 (16) | 156,776 | 657,120 |
| Cyclotron | 79 x 79, cell 0.5 | 32 | 15,540 | 599,548 |
| Danger Zone | 131 x 131 | 24 | 271,264 | 665,572 |
| Downtown | 163 x 163 | 19 | 180,696 | 475,168 |
| Island | 302 x 212, cell 0.45 | 101 | 154,060 | 653,800 |
| Miyama | 173 x 193 | 158 (85) | 77,148 | 539,300 |
| Ray House | 389 x 389, cell 0.1 | 44 | 307,656 | 631,228 |

All nine use DOA2U's height scale 1024, DOA3's. Cyclotron's dat has two sections, not
the four CYCLOTRON_PORT.md lists.

---

## 23. Multi-area stages and the later stages' core pieces (rollback.487, implemented)

> **Multi-tier work is PAUSED** (the user, 2026-12-08: "finish all the single tier stages,
> leave multi tier stages alone for now").
>
> **Done, active and needed by the single-tier stages:**
> * the tier-partner relocation (ids 0x4E+ no longer read a character table);
> * the head-hit site;
> * Miyama's seasons (23.7);
> * the danger-group state 4;
> * `se_reset` stopping every stage SE, and `d2s_se_stop_all`;
> * `d2s_fog_override` and `d2s_roll`;
> * the effect engine's helpers (23.8).
>
> **Built but dormant.** These do nothing until a stage registers a `D2STiers`, a
> `lower_id`, circles or other-id variants: the tier switch and its hooks, transition
> rows, stairs, fall edges, the fall camera, datadvd.afs lookup (only files missing from
> datahdd.afs), the per-area height scale (every current stage is 1/1024), wall retyping
> and the move-boundary circles.
>
> **Paused and switched off:** the 0x21 -> 0xE cliff-edge default in the converter. A
> stage maps it in its AreaDef when it has a tier to fall to.
>
> **Not started:** splat row 9, scripted placement and the other-id variant loader.

The phase-2 shared-core pass built these pieces. They are in `d2s.c`, `d2s_tiers.c`,
`d2s.h`, `doa2u_stage.c` / `.h`, `recomp_manual.c` and gen hand edits tagged
`rollback.487`. Koku An keeps its own copies (`kokuan.c`, which is the template of the
shared fall code). It registers nothing, so its behaviour is unchanged. Rules 0 / 0.1 /
0.2 apply throughout: DOA3's gameplay where DOA3 has it, DOA2U's data fed into it, and
no carry-over into the next round.

### 23.1 Areas

* `D2S_AREAS` is 9 and `D2S_SECTIONS` is 24.
* DOA3's tier byte `A_TIER` 0xC59863 stays 0 / 1, because DOA3 indexes its rows by it.
  The real area is `d2s_area(s)`.
* `d2s_set_area(s, a)` writes the tier byte as the stage's `tier_of_area[a]` (below).
  Without one, the tier byte is `a > 0`.
* A tiered stage starts each round on area 0. 0x76DD0 zeroes the tier byte, and
  `d2s_tiers_floor` follows it.
* Not done: Opera's raw area 3, a flag that copies a section instead of converting it.

### 23.2 Height scale

* `g_d2s_hscale` (a host float) replaces 0x2511BC in all 27 reads in 0xDBE20, 0xDBFF0 /
  0xDC005 and 0xDC0E0 / 0xDC12A (recomp_0003.c).
* `d2s_after_floor` sets it from the area's `D2SGround.hscale`:
  * h >= 1 gives 1/h;
  * 0 < h < 1 gives h;
  * anything else gives DOA3's 1/1024.
* The converter's `ground_y` (wall cutting) uses the same scale.
* 0x82220's read of 0x2511BC is not a ground read and stays as it is.
* `d2s_ground_scale()` returns the current step.

### 23.3 A ground the stage rewrites (Suspension Bridge)

* `d2s_ground_grid()` returns the guest address of the current area's u16 cells, x-major
  (`ix * count_z + iz`). The height is `(cell & 0xFFF) * scale + ref_y + 1`, and the floor
  value is in bits 12-15.
* `d2s_ground_ref_y(y)` rewrites `G_REF_Y`.
* Write the cells from the stage's `draw(live)` while `live` is set. The core does not
  touch them afterwards.

### 23.4 Two tiers on DOA3's own switch

**The tables.** `d2s_tiers_boot` builds them at `d2s_names_init`:

* **Tier partners.** The table 0x2FF818 is relocated to 0x100 bytes: DOA3's 0x4E bytes,
  then 0xFF for every other id. Before this, ids 0x4E+ read a character table, so 0x57 got
  partner 7 and 0x58 got 8.
  * All 23 gen readers use `g_tier_partner`, and the two bound checks use
    `g_tier_partner_last`.
  * A pair is declared on the upper's `k_stage` row with `D2SStageInfo.lower_id`, the
    lower's DOA3 id (another `k_stage` entry). The upper's byte gets that id and the
    lower's gets 0xFE, as in DOA3's pairs.
  * Koku An's walkway path at 0xA8D38 now takes the "no partner" route. It is equivalent.
* **TransitionDefinitions.** 0x21FC58 is relocated to `g_trans_defs`, which 0xA8370 and
  0xA8420 read.
  * DOA3's rows are copied, then one row per tiered imported stage (a `D2STiers`, or the
    lower of a pair): DOA2U's 0x6A7E98 row with the id byte set to the DOA3 id.
  * Each row's ExtraInfo gets a guest copy with `D2S_AREAS` rows of 0x14 bytes. DOA2U
    indexes them by SubStageID, and the gen edit at 0xA8370 / 0xA83A5 indexes them by
    `d2s_trans_index` (the area).
  * A tiered stage with no DOA2U row gets a type-2 row (same space: SetupFloorAndWalls
    only).

**The switch.**

* 0xDBCC0 (gen edit at its entry) calls `d2s_tier_next(faller)` for a stage with
  `D2STiers`. It:
  * asks `next_area`;
  * picks the partner when the row's ExtraInfo[area] +0xE is 1 (0xA8510 swaps the bank);
  * sets the tier bytes, the pending area and the TID;
  * runs 0xA8460, as DOA3 does.
* 0xA8510 then re-bases by ExtraInfo's offset and rotation, and SetupFloorAndWalls lands
  in `d2s_tiers_floor`, which puts the pending area.
* **ExtraInfo +0x10 does not mean the same in both games** (2026-12-24).
  * DOA2U (0x102DC0): put the faller at the row's position, not turned, and move the other
    fighter, the targets and the camera by as much.
  * DOA3 (0xA8370): Lorelei's turning floor (0x1197F0).
  * `row_put_faller` turns such a row into the plain offset it comes to, and `row_put_after`
    gives the ground heights 0x5CE7F0 and 0x9B2834 the row's own y. It writes to the guest
    copy, so the stage must put the row again for each transition (`d2s_trans_row_put`, as
    `up_next_area` does). Only Dragon Hill's T8 row has it set.
* **0xA8510 does not move the landing targets 0x5CE8CC**, and DOA2U's 0x102DC0 does.
  `d2s_landing_rebase(0 / 1)` around it, in recomp_manual.c, does it for imported stages.
* Per-stage data hooks:
  * 0xA68C0, fall damage: `fall_damage[tid]` when it is not 0, otherwise DOA3's (its
    default is 20, DOA2U's 0x14).
  * 0xA1F00, override (`d2s_landing`, 2026-12-20): DOA2U's stage-fall setup 0xF55A0.
    `landing(f, wp, tgt)` is the stage's FUN_0014AF60 and returns its mode. Bit 0 puts
    the fighter at `wp` (NoMove 0x9B2544). Bit 1 aims it at `tgt`: the air velocity
    0x5CE7D8 / 0x5CE764 over DOA3's time to that height (0xA3120 = DOA2U 0xF3820), the
    facing (+0x14 / +0x1C, turned round unless +0x45 is a back orientation), and the
    landing 0x5CE8CC, which the jumper aims at. Writing only 0x5CE8CC is not enough:
    the faller keeps DOA3's velocity and lands elsewhere (Aerial Gardens, 2026-12-20).
    Where the stage gives no answer, DOA2U asks its table 0x69EED8 (stairs,
    `d2s_tumble_place`), then the switch on the stage inside 0xF55A0 (0xF5A6C):
    `landing_by_stage`. Read that switch for every new multi-area stage.
    The jump (move 0x39) and stage-fall throws (`d2s_fall_throw`, 0xA96A0 kind 1) stay
    DOA3's, as DOA3's own stage cases in 0xA1F00 leave them.
  * 0x21DD0, override: DOA2U's scripted shots 0x64A560, keyed by stage, TID and fighter,
    when `fall_shots` is set. This is `kokuan.c`'s `nk_fall_camera` generalised.
  * 0xA6F80, override: `jump_anchor(jumper, xyzw)` when the stage's
    GetStageTransitionAnchor case reads the jumper (Aerial Gardens 0x15EF80), once a
    transition; else `jump_anchors[tid]`, the anchor nearest to the fall's start.
  * 0xA72A0, gen edit: no wait for the drop when the TID is in `immediate_tids`, or
    on the way out of a stair area (the TID in force is in `stair_tids`). The fall *onto* a
    stair waits for its drop, as in DOA2U.
  * 0xA96A0, gen edit: no stage-fall throws in the areas of `cliff_throws_off`.

**The re-base test.** `DOA3_D2S_REBASE_TEST="dx,dy,dz,rot"` adds the offset to copies of
Lost World's (0x36 / 0x40) and DOATEC's (0x35 / 0x3C) ExtraInfo rows. This is the hand
test of 0xA8510's re-base, which DOA3 has never run with a non-zero offset.

**How a stage file uses it.** Fill a `static const D2STiers` and call
`d2s_tiers_set(D2S_X, &t)` in `boot`:

* `tier_of_area` gives the tier byte per area.
* `next_area(f, x, z, area, &tid)` is DOA2U's GetNextTransitionID. It must be side-effect
  free; -1 means DOA3's rule.
* `fall_damage`, `immediate_tids`, `stair_tids`, `landing`, `fall_shots`,
  `jump_anchors[tid] = { DOA2.xbe va, n }`, `jump_anchor` (last member: positional
  initialisers stay valid).
* `edges[area] = { va, n, kind }`: the fall edges (kind 0 segments {x0,z0,x1,z1}, kind 1
  polyline sets {ptr, u8 count}).
* `stairs[area]`, `cliff_throws_off`, `place` (reserved for Suspension Bridge's scripted
  placement).
* `d2s_tid(s)` and `d2s_prev_area(s)` give the last transition.

**datadvd.afs.** The lower tiers of Dragon Hill, White Storm, Aerial Gardens night and
Demon's Church, and Opera 0x0B, are there.

* A file that is not in datahdd.afs is looked up by name in `D_2U\datadvd.afs`, the
  costume import's archive (size 381,280,256; FNV checked at its import). It is stored
  per file as `s_file[k].arch`.
* A stage row only names its files: `stage_WAL.xpr` and `sWAL_dat.bin` are found there
  (host test).

### 23.5 Transitions DOA3 lacks

* **Stairs** (`IsStairTransition` 0x101D60). `stairs[area] = { polyline sets va, n, tid,
  to }`. A fighter past the edge switches the area at once through `d2s_set_area`, with no
  fall, in `d2s_tiers_frame`.
* **The stair tumble** (`d2s_tumble.c`, shared, 2026-12-24). A fighter knocked onto a stair
  tumbles down it to the foot, then the other fighter jumps after it and the next area
  begins. **A stage only gives `stair_tids`**; its ground must keep DOA2U's floor types 6 / 7
  at the foot (`doa2u_stage_floor_type`), and `next_area` must lead from the stair to the
  area below. On it: Safari, Shrine, Great Wall, Dragon Hill, Suspension Bridge, Opera.
  * *Moves.* DOA2U's 0x234-0x23A (start by landing 0x234-0x237, long roll 0x23A, end 0x238 /
    0x239) with their AnimDefs 0x22BC-0x22C2 and seven motions are read from the player's
    files at boot, as the vault's are, and carried by DOA3 moves 0x4258-0x425A and
    0x425C-0x425F (played only on Lorelei, Azuchi and DOATEC) while an imported stage is on.
    The log says `the stair tumble (moves 0x234-0x23A): imported (7 motions)`.
  * *Rules* (DOA2U -> the DOA3 override): **the start** `FUN_000F55A0` -> `d2s_landing`: the
    table 0x69EED8 ({stage, TID, points, n}; a point = start xyz0, target xyz0) puts the
    faller at the nearest point's start and aims it at that point's target; a target within
    1.0 of a wall (Dragon Hill's) moves the fall off it, as 0xF63F0 does; landing 0x106480 ->
    0xAB540; what follows a tumble move -> 0xABF50; the landing at once below the stair
    0xF6A20 -> 0xA2800; 1.6 further on for the TransitionIDs of 0xF2BF0 (not Opera's)
    0xF63F0 -> 0xA1F00; the other's jump at the reach 0x6E27E8 from floor 7, 0x1027B0 ->
    0xA6F80; damage 0x10CF8F -> 0xAE290 (danger zone state 3: the stage's fall damage once, 1
    for each later hit, never the last health); the combo goes on -> 0xB5090; no splats
    0x107550 -> 0xA7990; no tilt to the slope 0xE952D -> 0x98180.
  * *Stage-fall throws skip the stair and the tumble* (the user, 2026-12-24). DOA2U 0x108200
    (at 0x108650): when the switch led onto a stair and either fighter is in the fall of a
    stage-fall throw (0x6A8210 +6, kind 5), it switches once more. The port does so in the
    0xA8510 override (`d2s_stair_throw`). Before that, DOA2U does not switch while the thrower
    is still in the throw's start move (0x1083CC); DOA3's 0xA72A0 has no such wait, so over
    Safari's short drop it switched too early and the pair stopped on the slope: gen edit,
    `d2s_switch_waits`. The common landing prediction (0xF63F0 = DOA3
    0xA1F00) then moves the pair together off the wall it is behind in the area below:
    Safari about 5.7 out over the water, Great Wall about 16 to the platform at the foot.
    That is both games' own code, not a placement of ours.
  * *Testing:* `DOA3_D2S_HIT_LEN=n` runs n frames after the fall (default 300).
    `DOA3_D2S_HP=1` leaves the falling P1 1 health: the landing is the KO, and the replay has the fall.
* **Immediate switch.** DOA3's dead 0xC / 0x29 test at 0xA72A0 now also asks
  `d2s_immediate_switch()`.
* **Fall edges** (Koku An's 0x105380 push-out and its half-speed reflection of the air
  velocity) for a FALLING fighter, by data: `edges`.
* **Cliff edges 0x21** (paused: the default is off, map 0x21 -> 0xE in the AreaDef) become DOA3's 0xE. DOA3's
  CheckStageFallThrowRequirement 0xA96A0 kind 0 accepts a 0xE (pass-through) wall within
  reach on any stage but 0x28 / 0x32, which is DOA3's own stage-fall-throw edge. Turn it
  off per area with `cliff_throws_off`.
* **Scripted placement** (Suspension Bridge T5-T8): `D2STiers.place` is reserved. It is
  not wired yet.

### 23.6 Props, walls, head hits

* **Head hits.** The site is the end of DOA3's 0xB7180 (UpdateHitStates' twin), next to
  Beach's cases 0x38 -> 0xF1DD0 and 0x47 -> 0xEE7C0. `GuestStage.head_hit(f)` returning
  1 gives DOA3's reaction 0xBADB0 (move 0x423B, DOA2U's common move 0x20C).
* **Moving, turning props** (Safari's hippos, 2026-12-24): `D2SProps.yaw(i)` turns prop i's
  oval, and the collider callback gives its place each frame. In DOA2U a prop's impact runs
  before the wall splat's stage event of the same contact; the port's `D2S_EV_SPLAT` can come
  first, so a stage that picks its event by the prop lets the impact take it over
  (`sf_prop_impact`).
* **Circular boundaries** (Demon's Church): `d2s_move_bounds_circles(s, area, {x,z,r}[],
  n)` at boot (up to 8 an area). They become 16-gon sets after DOA2U's polylines, with
  type 0x11 as DOA2U (DOA3's 9).
* **A transition whose id is not its area** (Aerial Gardens, Dragon Hill's T7 / T8): DOA2U indexes
  ExtraInfo by TransitionID, the core by area. The stage's `next_area` calls
  `d2s_trans_row_put(stage, area, tid)` before it returns, or DOA3 re-bases with the wrong row.
* **A passage area** (Dragon Hill's shaft; DOA2U 0x107FD0's end): `D2STiers.pass = { 1, area, y }`. A
  faller down to y there takes the next transition at once, without landing. A stage id that
  changes in mid-fall restarts DOA2U's fall shot (`d2s_fall_camera`), as 0x3C8D0 does.
* **State left by a draw callback:** DOA2U's list callbacks push and pop the world matrix. A dispatcher of
  ported callbacks must save and restore `d2s_w`, or the next object draws with their matrix.
* **Run-time wall types** (Great Wall's breaks): `d2s_wall_set_type(index, doa3_type)`
  returns the old type. The core restores the originals when the round resets.
  `d2s_wall_count()` gives the number of walls.
* **Splat row 9** (0x2D3C90) is reached in 0xA7990 only for DOA3 stage 0x3F
  (loc_000A7D3B: id - 0x34 - 1 - 0xA). An imported stage needs a routing edit there, as
  `d2s_prop_reaction` does. This is left for Demon's Church.
* **Danger group** (DOA2U 0x101B10): the caller 0xA8C8D in 0xA8B10 now approves state 4
  for `d2s_danger_stage()`. 0xA8EC0's 0xC / 0x18 walls still ask 0xABAE0, so a danger
  stage gets no over-the-wall fall unless 0x101B80 also approves it.
* **Match levels** (move boundaries): the higher levels' group, as before. Biolab 0x18's
  only set (0x440CB8) is level 1 only, so Biolab gets none.

### 23.7 Variants (Stage Select)

* **Looks of one id** (Miyama's seasons, MIYAMA_PORT.md).
  * `doa2u_stage.c` has a variant table: spring 0x3F MISM, fall 0x40 MIAU, winter 0x41
    MIWI, whose floors map 0..14 to 6 and 15 to 8.
  * `doa2u_stage_set_variant(s, v)` serves the variant's xpr, env bank and dat under the
    stage's T: names. The footstep ids follow the bank.
  * `d2s_variants_looks(s, n, usable, apply)` registers them. Miyama's is
    `mi_season_ported` / `mi_set_season`.
  * On a change, `d2s_variant_select`:
    * reloads the lights, fog and fighter-light rows, the SE records and the two rooms,
      all by the variant's DOA2U id;
    * clears `g_awLoadedStageBySlot` and the loaded-bank ids 0x5B208E / 0x5B2090 holding
      the stage, so DOA3 loads the files again.
* **Stage Select.**
  * The 0xD83B0 override steps the host variant on an imported row with pad bits 1 and 2.
    DOA3 then plays SE 0x23 and reloads the preview: 0xCD700 gives the same id.
  * The 0xCD760 / 0xCD790 overrides show the arrows while the variant can move.
  * The readers of the 16-byte variant array still read 0 for imported rows.
  * rollback.491: the Stage Select arrows (0xD2760) and the preview reload (0xD30B0 /
    0xD3590) for imported rows are in 26.2.
* **Automatic picks.** LoadStageFiles 0x86120 (gen edit) calls `d2s_before_load`. The
  player's pick is kept when Stage Select had the row highlighted within the last 3 s.
  Otherwise a random usable variant is chosen: Random, Arcade, Survival, Time Attack,
  Team, Watch and CPU.
* **Variants that are other ids** (Opera {0x0A, 0x0B}, Aerial Gardens night):
  `d2s_variants_set(s, ids, n)` stores them. The Stage Select side is the same, but no
  loader is wired yet; finish it with the first such stage.

### 23.8 Other shared helpers

* `d2s_se_move`, `d2s_se_fade_stop` (0x2650D0), `d2s_se_restart` (0x26A6E0) and
  `d2s_se_stop_all()` (the training modes). All are refused during replays.
* `se_reset` now stops every emitter's SE, as DOA2U's stop list 0x77ED40 does.
* `d2s_camera_index()` and `d2s_camera_cut()`.
* `d2s_roll`, the active camera's +0x34 as a 16-bit angle, next to `d2s_yaw` and
  `d2s_pitch`.
* `d2s_time_step()`, the replay's speed and direction.
* `d2s_occluder_clear_fighters()`, which is 0x14B4D0 alone.
* `d2s_fog_override(fog)`: a stage's fog for this frame. It is applied at once and over
  SetStageFog's until the next frame (Biolab's and Cyclotron's flashes). It is timed by
  `d2s_live_frames` and kept to the stage that set it (2026-12-12). It used to be timed by
  `s_frames`, which only the test autopilot advances, so in play the first override ever
  set never expired. A stage scrolled past on the Stage Select reel (Opera, Ray House,
  Danger Zone, Cyclotron) gave its fog to every imported stage fought after it. Don't time
  play-time state by `s_frames`.
* Testing: `DOA3_STAGESHOTS=1` takes screenshots 30, 120 and 300 frames after the stage or
  the game mode changes, and logs the live fog (0xA49780) with the stage's own row. It is
  passive and drives nothing.
* Host water callbacks at guest addresses: the trampolines 0x10E00 + 8i
  (`d2s_guest_fn_*`), served by `recomp_lookup_manual`. The water draws 0xE5740 /
  0xE66D0 switch on `d2s_water_stage()`, and the crowns' alpha takes
  `d2s_water_crown_k()`.
* A second stage file (Safari's sSV_mot.bin) is read on the host by the stage
  (safari_actors.c); skinned objects: 24.1. Not done: floor 7 (decide per stage).

### 23.9 Hand tests (rollback.487)

Run the game with `DOA3_SINGLE_WINDOW=0` and `Logging=1`, then:

1. **Boot.** The log shows these lines:
   * `tier-partner table at 0x...`;
   * `TransitionDefinitions: DOA3's N rows and M imported`;
   * for Miyama, `variant` lines on season changes.
2. **DOA3's own pairs are unchanged.**
   * Fight on Lost World and on DOATEC, and fall to the lower tier.
   * The landing and camera must be as before.
   * Koku An's walkway fall must be exactly as before.
3. **Re-base test.**
   * Run with `DOA3_D2S_REBASE_TEST=1,0,0,0`, then with `0,0,0,8192`. The log reports
     `re-base test`.
   * On Lost World and on DOATEC, the fall lands 1 unit along x in the first run, and
     rotated by 45 degrees in the second.
   * Report what you see: DOA3 never ran a non-zero offset.
4. **Miyama seasons.**
   * In Stage Select on Miyama, left / right step through the ported seasons. Each step
     plays the cursor SE, and the preview reloads with that season's look and ambience.
   * Fight on the season chosen: its look stays through every round and the replay.
   * Pick Random or Arcade: a season is chosen at random (the log says `automatic pick`).
   * Winter is slippery everywhere.
5. **Every imported stage.**
   * At a round reset, no stage SE keeps playing from the previous round.
   * Cyclotron's danger walls still give their slam, with no fall over the wall.
   * **Check both fighters after each transition, not only the one who falls**: where the other
     one jumps from and lands. Dragon Hill was called done with the jumper 25 units off.
     `DOA3_D2S_HIT` logs both, frame by frame; `DOA3_D2S_HIT2` adds a second fall in the round.
     The victim goes on the outer side of the attacker.
6. **Other stages.** Burai Zenin's rain draws after the fighters, and its lightning lights
   them. Aquarium's three splat SEs play, and are cut at the reset.

## 24. Shared effect engines (d2s_fx)

DOA2U's stage-effect engines are ported once, in `doa3/src/game/recomp/d2s_fx_*.c`,
with one header, `d2s_fx.h`. A stage file calls them the way DOA2U's stage code calls
the originals. Each entry point names the DOA2.xbe function it ports. Constants and
tables are read from the player's DOA2.xbe at run time (rule 0). The Ghidra names and
plates end in "doa3-recomp: <file>".

| Module | File | DOA2.xbe | Entry points | State |
|---|---|---|---|---|
| Common | d2s_fx_curves.c | 0x3352A4 Random, 0x14B2A0 | `d2s_fx_dat` / `_dat_section` (the slot's LNK dat), `d2s_fx_rand` / `_srand` (MSVC LCG), `d2s_fx_time_step` (1), `d2s_fx_sin16` / `_cos16` | compiled |
| Curves | d2s_fx_curves.c | 0x14AAC0 `ReadCurveTableFromDat`, 0x14AB10 `ResetKeyframeCurve`, 0x14AB80 `StartStageCurve`, 0x14ACF0, 0x14BC40 `StepStageCurve` | `d2s_fx_curves_load`, `_curve_init`, `_curve_start`, `_curve_left`, `_curve_step` (the 0x20-byte DOA2U layout) | checked against the gen code, not run in game |
| Texanim | d2s_fx_texanim.c | 0x286330, 0x286380, 0x2863B0, 0x2864D0, 0x286590, 0x286620 | `d2s_fx_set_texture`, `_set_texcoord`, `_stream_vb` / `_ib` (DOA2U stream k -> DOA3 {0, 2, -, -}), `_uv_scroll` (layout 0x7AFF68), `_render_flags` (the material word +8: low half blend, high half 2 = no depth writes) | compiled |
| Wind | d2s_fx_wind.c | 0x26B110-0x26BBE0, blocks 0x7ADB80[DOA2U id], win scale 0x7ADD10 | `d2s_fx_wind_reset(id)`, `_set_block(xbe)`, `_step(paused, win_pose)`, `_at(out, delay, pos)`, `_blast(pos)`, `_wave` | compiled. Yozakura keeps its own copy (another RNG) |
| StageFx | d2s_fx_stagefx.c | 0x2647B0-0x2678F0, 0x14B690, 0x1FCF00 | `d2s_fx_sfx_init` / `_update` / `_draw` / `_list` / `_list_plain`, `d2s_fx_cyl_fades`, `d2s_fx_locators_build` + accessors, `d2s_fx_sfx_draw_at_group`, `d2s_fx_tracks_*`, `d2s_fx_track_*`, `d2s_fx_se_at_fighter` / `_se_at`, `d2s_fx_menu_backdrop` (0) | compiled. Op 5's two-pass draw is one draw. Op 2 cannot turn depth writes off for one draw |
| Lens flare | d2s_fx_lensflare.c | 0x276910, 0x2775B0, 0x276D40, 0x276EE0 | `d2s_fx_flare_init(f, suns, elems, limits)`, `_reset`, `_occlusion` (pass 0, before the scene), `_draw(f, strength)` (late, `d2s_late`); `f->call` is the sun's callback, `f->paused` the flicker hold | compiled, not run in game |
| Glow | d2s_fx_lensflare.c + d3d8_post_glow.c | 0x2761C0 / 0x276830 | `d2s_fx_glow(threshold, tfactor, div)`: NOP marker 0xAE, bits 16-23 the divisor (0 = 3, Yozakura's) | built. 2026-12-23: the shared pass matched to DOA2U, for every stage: the targets are 1440 / div x 480 / div times Reflection resolution (section 29; the fights' frame is 1440 x 480, mode 0xE65948 = 1 set by 0x281DA0; they were 160 x aspect wide), and the bright pass reads the frame with GAUSSIANCUBIC (MIN / MAGFILTER 5: 1 2 1 / 2 4 2 / 1 2 1 at that frame's texels; it was a box over the target texel). Small highlights glowed at about half DOA2U's strength before |
| Camera shake | d2s_fx_shake.c (rollback.488) | 0x35090 SetShake, 0x35120 StartCameraShakeEvent, 0x38E80 UpdateCameraShake, 0x39170 ApplyCameraShakeChannels; tables 0x54FE0C / count 0x54FE38 | `d2s_fx_shake_set(type)`, `_start(params va)`; the core steps it (d2s.c, live frames), resets it with the round and applies it in the ApplyCameraForFrame 0x29E30 override (eye / target / roll / fov for that activation, restored at the present like the free camera's). DOA3 has no copy (no SetShake body in Default.xbe) | built: Danger Zone's wobble, Ray House's win pose |
| Water | d2s_fx_water.c | 0x27C400-0x2801E0 = DOA3 0xE4BB0-0xE8290 | `d2s_fx_water_init(height, low, floor)`, `_reset`, `_update`, `_draw` | compiled. This is a thin adapter on DOA3's own copy |

The engines use these mechanisms:

* **Lens flare visibility tests.** DOA2U counts the sun's pixels with
  `D3DDevice_Begin/EndVisibilityTest`. Here the guest writes NOP markers 0xB0 / 0xB1
  (the test id in bits 0-7) around the sun's draw. `nv2a_pgraph_d3d11.c` turns them
  into D3D11 occlusion queries (`d3d8_occlusion_begin` / `_end` / `_result` in
  d3d8_post_glow.c).
  * A result is collected without a stall. It arrives a frame or so later, as DOA2U's
    does.
  * A test whose last one is still in flight is skipped, as DOA2U does. After 8 tries
    with no result it is given up.
  * The sun and the elements are drawn now: their material words are 0 for the call
    (0x17D900).
  * The elements use CONSTANTCOLOR / ONE with the blend colour (0x4034C, cache
    0x1EB09C).
* **Water.** DOA3 kept the module. The adapter calls it in the order DOA3's Beach uses
  (0xEA640 / 0xEA7B0):
  * the 12 bone-height rings (DOA2U 0x27D840, inlined by DOA3) go at 0x9BB908, 0xF8
    bytes each;
  * the callbacks go in DOA3's slots: height 0x9BF5AC = DOA2U 0xE650A4, low-cell test
    0x9BF5F0 = 0xE650F0, floor test 0x9BB900 = 0xE613F0.

  A callback is a guest address, so a host port of one needs a `recomp_lookup_manual`
  entry. The draws 0xE5740 / 0xE66D0 give an imported id their default case. A
  stage-specific factor (Burai Zenin's crowns at x0.25) needs a gen hand edit.
* **Not ported yet:**
  * the shimmer pass (0x27AED0-0x27BE10, pixel shader 0x7AF5D8);
  * morph blocks;
  * the snow / water spray pool by mode (0x2717A0: mode 0 Koku An, mode 1 Island;
    kokuan.c keeps its own);
  * the particle emitters (0x26D610-0x26F1D0);
  * the baked-motion player (DOA3's 0xE1820 family; feed DOA3's copy).

### 24.1 Added in phase 2 (the list above is now done except the refraction)

DOA3 has none of these engines, so each one is a port of DOA2U's code. Every
table is read from DOA2.xbe at run time. See d2s_fx.h for each signature.

* **Shimmer** (`d2s_fx_shimmer.c`, 0x27AD70-0x27C9C0).
  * `d2s_fx_shimmer_create / _speed / _tile / _step / _items_load / _draw / _screen`.
  * The heat-haze copy and its distortion run as a host pass in d3d8_post_glow.c,
    started by NOP markers 0xB2 / 0xB3.
* **Morph blocks** (`d2s_fx_morph.c`, 0x5DAA0 / 0x5DB80, with the kernels 0x5DE00-0x5EEE0).
  * `d2s_fx_morph_prepare(m, block, obj, mirror, rel)`, then set
    key_a / key_b / key_0 and the weights from `d2s_fx_morph_key`, set dirty, and call
    `d2s_fx_morph_apply`.
  * The writes go straight into the converted object's vertex buffer.
* **Ground dust emitters** (`d2s_fx_emitter.c`, 0x26D610-0x26F1D0).
  * `d2s_fx_emit_init(a, b, c, scale)` sets up the emitters.
  * `_ground` is the spawner from the fighters' 6 bone lines (0x7ADF38).
  * `_update` and `_draw` / `_draw_faded` run each frame.
  * `_set_filter` sets the floor test (default 0x26F190); `_set_spawner` sets the spawner.
  * Users: Safari, Prairie, Great Wall and Suspension Bridge.
* **Baked-motion player** (`d2s_fx_motion.c`, DOA2U 0xE1820-0xE3370).
  * DOA3's 0xE1820 lies in the middle of its leaf spawner; DOA3 has no copy of this player.
  * The `D2SFxMotion` struct is the 0x7C-byte player.
  * `_start / _blend / _queue / _step / _part`.
  * `_draw` (0xE2F60 / 0xE3170 / 0xE2600), `_draw_cb` (per-part alpha) and
    `_draw_herd` (0xE2120 / 0xE2AC0 / 0xE2D00).
  * **Joint objects** (2026-12-24) are skinned on the CPU, a copy for each draw, because the
    renderer has no NV2A skinning. A DOA2U object whose +4 is 1 has 0x24-byte vertices
    (position, weight, normal, uv). The converter packs them to 0x20, keeps the weights after
    them and marks the object's +0x28 (`DOA2U_OBJ_WEIGHTS`). The stage gives the copies room
    in its slot with `d2s_fx_motion_joint_room(off, size)`; without it they are drawn rigid.
    Read at the wrong stride they come out as shards. Only Safari (89 objects) and Suspension
    Bridge (14) have them.
* **Snow / water spray by mode** (`d2s_fx_spray.c`, 0x2717A0 / 0x26F920 / 0x26FD40 /
  0x26F350 / 0x26F720).
  * `d2s_fx_spray_create(mode, cfg, floor_cb, island)`, then
    `_emit / _frame / _draw / _clear`.
  * White Storm upper uses mode 0 with cfg 0x6FF108; Miyama winter uses mode 0 with
    cfg 0x747980; Island uses mode 1 with cfg 0x6ED3F4.
  * Koku An keeps kokuan.c's own copy, unchanged.
* **Glow limited to a rectangle** (Biolab_Glow 0x178D20).
  * `d2s_fx_glow_screen_rect(rect16, x, y, z, h, w)` is 0x275E70, and its result
    gates the glow.
  * `d2s_fx_glow_rect(threshold, tfactor, div, rect16)` sends marker 0xB4 (x0, y0) and
    marker 0xB5 (x1, y1) as 12-bit signed pixels, then the usual 0xAE glow.
  * The host takes the bright pass from inside rect/16 ± 20 and composites only
    inside that rect. The rect is used by one glow only.
* **Screen flash** (0x281B00, DAT_E65AB0).
  * `d2s_fx_screen_flash(argb)` writes DOA3's own next-clear colour, 0xA48CE0.
  * DOA3's main loop clears with it at 0xA6477 and zeroes it at 0xA6492. This is the
    same mechanism, so DOA3's copy is fed.
* **stagefx additions.**
  * `d2s_fx_sfx_update_b(s, cut, cam, stage, sort)`: the sort receives
    `D2SFxBuckets`, which holds 0x265720's three buckets, each sorted far to near. The
    sort writes `out` / `nout`. Use it for DOA2U's custom sorts such as Biolab's.
  * `D2SFxList` is an effects render list: `d2s_fx_list_create(l, objects)` (0x400
    bytes an object, heap), then `_begin`, the faded draws, `_end`, and later `_run`
    (DOA3's 0x180730).
  * Faded draws made between begin and end go to this list instead of the frame's last
    list (0xAD8A78, about 520 objects). Check `_room` before each draw.
* **Not ported: the liquid refraction family** (0x27FFC0-0x281400, Biolab tanks E14 /
  E15 / E18 / E20). The Ghidra names and plates are written. The pieces are:
  * the setup;
  * a 256×256 target 0xE65268;
  * 17 bump maps of 128×128 in V8U8 (format 0x28);
  * vertex shader 0x7AFD0C / 0x7AFB48;
  * a pixel shader made by 0x14B380 from a D3DPIXELSHADERDEF. It has 4 combiners and
    texture modes 2D plus BUMPENVMAP ×3 (0x318C1).
  * the draw states 0x2807F0: c96 = WVPᵀ, c100 = Wᵀ, c110-c114 and c190 / c191;
    alpha func 0x204; TFACTOR 0x46000000;
  * the BUMPENV matrices 0xE65430 / 0xE65470 / 0xE654B0, stepped each frame by 0x280330;
  * the scene rendered into the target through a callback (0x2811E0);
  * the frame buffer registered as a texture (0x2813B0).

  Two things block it:
  1. The host's NV2A combiner path supports only texture mode 2D, not mode 6
     (BUMPENVMAP, with the bump matrix registers per stage).
  2. d2s has no pixel-shader create helper. DOA3's CreatePixelShader would build the
     shader from DOA2.xbe's def, the same way d2s_vsh_create builds a vertex shader.

  Once both exist, the port is direct: d2s_mirror_create(8, 8) gives the target, plus
  an unmirrored begin.

  2026-12-20: both now exist, through the reflective water (`d2s_rwater`,
  d2s_mirror.c; AERIALGARDENS_PORT "The water"):
  * The host draws BUMPENVMAP stages through marker 0xB6 / `nv_bump_draw`, and V8U8
    textures as R8G8_SNORM. The combiners take BLUE_TO_ALPHA.
  * The pixel-shader object is built from the D3DPIXELSHADERDEF ({1, 1, &def, def},
    as CreatePixelShader 0x349490) and set with DOA3's SetPixelShader 0x1E1680.
    `d2s_rwater_create` shows how.
  * Two things are still missing for Biolab's tanks. First, a helper that takes any
    def. Second, the frame buffer bound as a texture (0x2813B0).

## 25. Single-tier fixes (rollback.490)

These are the rules the eleven single-tier stages needed after their first ports.
Follow them for every stage.

### 25.1 Guest memory

* **Nothing of ours in the low heap.** Below 64 MB is DOA3's: the guest D3D masks
  addresses to 26 bits, so DOA3's own blocks must stay under it. A 4-fighter Tag match
  ran it out when stages kept their targets there.
  * GPU scratch (mirror and shimmer targets) lives in the slot's own xpr buffer, past
    the stage file: `d2s_slot_scratch(off, size)`, with `D2S_SCRATCH_MIRROR` /
    `D2S_SCRATCH_SHIMMER` keeping users apart. 0 means no room: the effect turns off.
  * The SE buffers are in the high heap.
  * The Stage Select art sits at the top of the low heap (0x04E8B000 up).
    `d2s_make_texture` masks with 0x07FFFFFF (27 bits, the host NV2A's width).
* With all of this, a Tag match peaks at about 50 MB of the low heap's 66 MB, with no
  allocation failures (`[HEAP]` log lines).

### 25.2 Two slots: the loaded stage is not always the drawn one

DOA3 has two stage slots (`A_STAGE_BANK_INDEX` 0xC59865 is the active one). The slot
being loaded is often not the active one: the next fight's preload, or the stage the
Stage Select highlights.

* `d2s_stage_loaded` resets a stage's area only when that stage is the one drawn.
* A stage that rebuilds state on load uses `d2s_take_load(s)`. It returns 1 once, when
  the stage was loaded again into the slot being drawn. Do not rebuild from the load
  hook itself.

### 25.3 Materials: DOA2U's CullType reaches DOA3

DOA2U's material CullType (+0xC; ApplyMaterialRenderStates 0x286C00) holds:

* bits 0-1: the cull mode (0x7B0278: none, D3DCULL_CW, D3DCULL_CCW);
* bit 2: fog off;
* bit 3: depth writes off.

The converter (`doa2u_stage_convert_xpr`) now writes DOA3's equivalents:

| DOA2U | DOA3 | Read by |
|---|---|---|
| bits 0-1 | each strip's cull word (0, 0x900, 0x901) | 0x17D900, 0x180730 |
| bit 2 | material word 0, bit 0 (`0x80000001`) | 0x17E8F0 (`D3D_g_DeferredRenderState` = fog) |
| bit 3 | material word 2, high half = 2 | 0x17DF00, 0x180730 (z-write off) |

Before this, every sky dome drew fully fogged (Island and Burai Zenin went flat grey).
Every one of the eleven stages has 1-48 fog-off materials; Aquarium, Cyclotron,
Koku An and Ray House also have depth-write-off ones.
`d2s_fx_render_flags` (SetXPRObjectRenderFlags) writes the same word-2 high half.
DOA3 ignores it on opaque materials (low half 0), and so does DOA2U's opaque path.

Its low half routes the material as well. DOA2U's alpha 1 writes id low byte 3, its
depth-sorted list 3 (DrawOpaqueObject 0x288AA0, DrawObjectIfVisible 0x287B20;
FlushRenderQueue sorts it and draws it after slot 1). DOA3's sorted list is word 2
(0x17D900 and 0x17DD20 both send 2 to it, and 0x180B80 runs it after hook 1). DOA3's 3
is not sorted (0x17D900: the stage list, 0x17DD20: the last list). So
`d2s_fx_render_flags(obj, mode, 1)` writes 2 (2026-12-20).

**Port every SetXPRObjectRenderFlags call** (0x2862C0 / 0x2864D0) of the stage's load
hook and Init, and of the reset functions they call. They change the file's materials
at run time, so the file's id / CullType are not what DOA2U draws with. On 2026-12-20
Koku An had none of its 24 (its window shafts, 16 sheets at (1, 1), wrote depth and
covered each other, the user: "the light shafts override each other") and Yozakura
none of its 9 (the cherry trees' canopies and the ground petals). An audit of the other
selectable stages (Aquarium, Burai Zenin, Cyclotron, Downtown, Island, Miyama, Ray
House) found theirs ported. To list a stage's calls: Ghidra's references to 0x2862C0,
by function, within the stage's code range.

### 25.4 Rumble: `d2s_fx_rumble`

DOA2U's StartRumble 0x292AC0 / UpdateRumble 0x292FE0 is ported once, in d2s_fx_rumble.c:

* Patterns come from DOA2.xbe: RumblePatternTable 0x7BE278, remap 0x4649F2.
* Distance falloff uses the table at 0x465B14.
* Output goes through DOA3's RequestFighterRumble 0xBB440, so DOA3's vibration option
  and its Tag pad sharing apply.

Call `d2s_fx_rumble_start(fighter, id, pos, prio, off, ch)` wherever DOA2U's stage code
calls StartRumble or StartRumbleNoSource 0x292BC0 (args: fighter, id, prio, off, ch).
The core steps it on live frames and resets it with the stage.

Users so far:
* Koku An's panel break: 0x2B6, prio 6, ch 0, fighters 0 and 1.
* Ray House's win-pose rigs: 0x863 when they come down (not in replays) and 0x864 when
  they rise, prio 7, ch 1, fighters 0-3.

Danger Zone's 0x862 belongs to DOA2U's intro, so it is left out.

### 25.5 Stage Select lists come from DOA2U

`doa2u_stage_select_lists(s)` reads DOA2U's Stage Select table 0x6E22A4:

* Rows are 0x18 bytes, with the stage id at +0xD.
* The spans at the table's head are {0,16}, {16,5}, {0,21}. FUN_001357A0 uses span 2
  (rows 0-20) for singles and span 1 (rows 16-20) for Tag and Team.

The core logs `[TAG] DOA2U's Stage Select: ...` for each stage. A stage with no row
(Miyama) goes to singles. A lower tier keeps `D2S_LIST_NONE`. When DOA2.xbe can't be
read, the k_g row's own lists apply.

Result: Aquarium, Cyclotron, Danger Zone, Downtown and Ray House are on both lists;
every other stage is singles only.

### 25.6 Sound banks

FindQueuedAudioBank compares only the low byte of the bank value, so an imported
stage's value must not equal any DOA3 stage's.

* DOA3 uses 19-26, 28, 29, 32, 35, 37, 39 and 40.
* Imported stages now use 27, 30, 31, 33, 34, 36, 38, 41-61. These were moved:
  Biolab 48, Danger Zone 50, Island 59, Ray House 60, Shrine 61.
* `stage_envs`' clash check skips lower tiers, which share their upper tier's bank.

### 25.7 Testing

* `DOA3_YOZTEST_MODE=3` runs a Tag match. Story, Tag, Time Attack Tag and Survival
  now fight on `DOA3_YOZTEST_STAGE` from the first fight.
* The fight-list builders 0x76E50 / 0x77390 / 0x776D0 / 0x77A70 are overridden
  (recomp_manual.c, overrides_3.1.txt) to call `d2s_test_fight_list`. Before this, Tag
  tests ran DOA3's own first stage and only preloaded the test stage.
* Run tests one at a time. Parallel runs fight over focus and screenshots, and they
  produced false hangs.

## 26. Selection and effect fixes (rollback.491)

### 26.1 Multi-tier stages off the lists

`stage_lists` (d2s.c) returns `D2S_LIST_NONE` for every stage from `D2S_SHRINE` on, so
the multi-tier stages are not in any Stage Select list, except Aerial Gardens by day
(`D2S_AERIAL_DAY`, let through on 2026-12-23), Safari, Dragon Hill and Great Wall (2026-12-24). The others' code still builds and
loads. Remove that line when their ports are taken up again.

### 26.2 Variants on the Stage Select screen

Three fixes make Miyama's seasons selectable and keep the arrows honest.

* **Arrows.** DOA3 draws them in 0xD2760: up when the variant byte is 2, or 1 with
  `var0 != var1`; down when it is 0, or 1 with `var2 != var1` (row ids in
  `g_stage_rows`, +1..+3). An imported row's byte is always 0, so every imported stage
  showed a down arrow. A gen hand edit (recomp_0003.c, loc_000D2862 / loc_000D28D2)
  asks `d2s_select_arrow(pos, dir)` first: -1 for a DOA3 row (DOA3's own test runs),
  else whether the host variant can step that way.
* **Preview reload.** Stepping a season calls 0xD30B0(0, 0, id). It returns at once
  when the preview slot (0x9B78A7) already holds `id` (0x5B20F8 + slot * 3; slot
  records 0x5B20F6 + 3 * slot are {state, ?, id}). `variant_reload` sets that id to
  0xFF in both slots so the files load again.
* **Preview switch.** The preview task (0xD2FF0) calls 0xD3590 once the requested id
  (0x9B78A6) is loaded. 0xD3590 switches only when the slot is empty or
  `g_bSelectedStage` (0x5A2608) differs from the id, and a season keeps the id. The
  0xD3590 override (recomp_manual.c, overrides_3.1.txt) sets 0x5A2608 to 0xFF when
  `d2s_select_variant_take_pending(id)` reports a season change.

Test: `DOA3_YOZTEST_MODE=7` with `DOA3_YOZTEST_VARSTEP` 1 (DOWN between shots), 2 (UP)
or 3 (one DOWN after the first shot). The log line `stage select: pad .., variant v of
n (up u, down d)` follows each press.

### 26.3 3D lines drawn inline (Burai Zenin's rain)

DOA2U draws the rain as world-space LINELIST through DrawVerticesUP (XYZ | DIFFUSE,
vertex shader 0x42, LineWidth 0.3-1.2, EdgeAntiAlias). The host's inline path took
every inline position as XYZRHW, so the drops became short dashes in the top-left
corner. `submit_inline_lines` (nv2a_pgraph_d3d11.c, next to `submit_inline_points`)
now handles a fixed-function 3D LINES / LINE_STRIP draw:

* each end is transformed with `nv_transform_position`;
* each segment is a quad SET_LINE_WIDTH surface pixels wide, in host pixels;
* under one host pixel, the quad is one pixel wide and its alpha takes the rest, as an
  antialiased line's coverage does;
* a segment with an end behind the eye or outside the depth range is dropped, as a
  point is.

2D lines keep the old path.

### 26.6 3D triangles drawn inline (Cyclotron's lightning and sparks)

The same gap as 26.3, for triangles. DOA2U draws Cyclotron's wall lightning as
world-space TRIANGLESTRIPs and its sparks as QUADLISTs through DrawVerticesUP. The
inline path read their positions as screen pixels, so a strip at x = 5 drew in the
top-left corner and nothing showed. `submit_inline_tris` (nv2a_pgraph_d3d11.c, after
`submit_inline_lines`) takes a fixed-function 3D TRIANGLES / TRIANGLE_STRIP /
TRIANGLE_FAN / QUADS / QUAD_STRIP draw:

* the guard is the lines' guard: a 3-float position, no transform program, a usable
  composite. Pre-transformed draws keep the old path (they run the passthrough
  program).
* each vertex is transformed with `nv_transform_position`, and keeps its diffuse and
  texcoord;
* the primitive is expanded to a triangle list;
* a triangle with a vertex behind the eye or outside the depth range is dropped, as a
  line segment is.

Two more things the host does not model for inline draws, met on the same draws:

* **TFACTOR as a colour argument.** The host draws texture x diffuse whatever the
  guest's stage 0 says. A stage-0 MODULATE(TEXTURE, TFACTOR) loses its factor.
* **Alpha op disabled.** On the Xbox that gives the diffuse alpha (1 when the format
  has no diffuse). The host uses the texture's alpha.

DOA2U's "texture x TFACTOR, alpha disabled, SRCALPHA / ONE" is therefore drawn as
XYZ|DIFFUSE|TEX1 (or XYZRHW|DIFFUSE|TEX1), with the factor in each vertex's diffuse,
stage 0 texture x diffuse, blend ONE / ONE. The sum is the same: screen += texture x
factor. See cyclotron.c `strip_states` and `flash`.

### 26.4 Lens flare elements

A flare element's first dword is an object id (0x27756C: `MOV EDX, [EDI - 4]`). The
port read it as a float and converted it, and 0xCE's bits as a float are a denormal,
so every element drew object 0. Island's sun showed as a column of slivers. All flare
users were affected: White Storm, Dragon Hill, Island, Danger Zone, Great Wall, Safari,
Suspension Bridge, Crimson and Miyama. `d2s_fx_flare_draw` now reads it with
`doa2u_xbe_u32`.

### 26.5 Shimmer overlay mask

0x27C400 (the screen shimmer, Cyclotron's gates) has a stage 1: stage texture item +0x18
(Cyclotron's 100). Its alpha multiplies the overlay's across the screen (ALPHAOP
MODULATE TEXTURE, CURRENT). `d2s_fx_shimmer_screen` binds it on stage 1 around marker
0xB3. The host reads stage 1's texture (`nv_stage_texture`, `d3d8_TextureSRV`) and
`d3d8_shimmer_overlay` applies its alpha. Cyclotron's texture 100 is a 64 x 64 DXT1 of
opaque white, so its haze looks the same as before; the mask is kept for fidelity.

### 26.6 Setup on load: the Stage Select reel's copy is the fight's

A stage was sometimes broken and sometimes not, because of three faults. Each one
depended on what was browsed before the fight.

**The fight does not load the stage.** At the Stage Select, the highlighted stage loads
into a slot (HandleStageDataLoaded). The reel then draws it, and its draw runs the
stage's load-time setup. Pick that stage and the fight uses the same copy: there is no
second load, and no `d2s_take_load`. A rematch also reuses the last fight's copy.
Whatever the load-time setup did in the reel is what the fight gets.

**The slot's dat.** `0xC590DC + slot * 4` is not the dat's own pointer. SetupFloorAndWalls
(0xDBA40) copies it there from the slot's file entry (`0x5A0D70 + slot * 12`:
{xpr, dat, ?}) at a fight's floor setup. In the reel it still holds the slot's last
fight's value, and that is 0 for a slot that has had no fight this session. The attract
demo uses slot 0, so slot 1 is the one that fails. Every load-time read of the dat then
found nothing: `d2s_fx_dat` / `d2s_fx_dat_section` for curves, locators, effect tables
and fades, and Yozakura's / Koku An's own readers. The fight kept that failed setup.
So the same stage worked when the reel put it in slot 0 and broke in slot 1, and which
slot it got depended on how many stages had been scrolled past. Every reader now
uses the slot's file entry (`A_SLOT_DAT` = 0x5A0D74, 12 bytes a slot). The buffers sit
at fixed addresses (0x03961000 / 0x03AA1000).

**Shared state is owned.** `d2s_deform.c` has one instance, used by Island, Koku An
and Miyama's winter, and each set it up only at its own load. Browsing left it on the
last deform stage browsed, so a stage picked from the reel fought on another stage's
grid. Fighter shadows (`d2s_deform_surface`, from 0x51790) also used the last set-up
grid on any stage, DOA3's own included. It now records the stage, slot and slot load
it was set up for (`d2s_slot_epoch`, counted in HandleStageDataLoaded for every stage).
Every entry point does nothing for anyone else. A stage takes it back with
`if (!d2s_deform_mine(cfg)) d2s_deform_setup(cfg);`, which first restores the last
owner's vertices if its file is still in its slot. **Rule:** a shared module that keeps
state from a stage's load has to be owned this way. One that a round resets (wind,
shake, rumble) does not.

**A fight's first round.** DOA2U loads a stage for each fight, so its "a load" state
is really a fight's: Danger Zone's +0x75 ("not the first round": the clock starts at
330 or carries on), Yozakura's fallen petals and blossom state, and Cyclotron's
lightning and sparks. On the reel's copy, Danger Zone's first round carried on from
the reel's clock (2094 and up). `d2s_take_fight_start(s)` is set with the round reset,
at a floor setup where neither side has won a round (Player +0x60). Take it before
`d2s_take_reset`. Load-time file setup (render flags, radius and sphere scaling,
texcoord sets) is not repeated there, because some of it is not idempotent.

Testing: `DOA3_YOZTEST_MODE=8` runs Sparring, then the Stage Select, then picks the
test stage (A) and fights on the reel's copy.

**The reel's reset (rollback.495).** The round resets above (`d2s_take_reset`, the SE
records, shake, rumble) hung off SetupFloorAndWalls, so they ran only in fights. In the
reel a stage got its load-time setup and nothing else. It carried on from wherever it
last was: a stage shown again from the copy already in its slot (for example, back at
the Stage Select after a fight on it) kept that fight's script, effects and sounds, and
whatever the other slot's stage had left in the shared modules.

* **DOA2U:** the menu scroll (StageScrollTask 0x69E80) loads each stage it shows
  (ForceStageLoad) and sets 0x87AD3A. That makes StageUpdateTask 0x14C610 run
  StageWorkReset 0x14C4A0 before the first draw: InitStageCollisionData with the scroll's
  SubStageID, ResetStageWind, ApplyStageShadowDirection 0x14C430, the ambient sound
  scripts and the stage's Init. It doesn't reset again between camera loops.
* **DOA3:** its stage task 0xE8030 runs ResetStageWork 0xE8290 on a slot or stage
  change, or when 0x599878 is set. The Stage Select's preview switch 0xD3590 sets it.
  0xE8290 calls SetupFloorAndWalls only when 0x598E80 != 0 (a fight). It then runs its
  per-stage init switch by id (0x33-0x4D), so DOA3's own stages restart at every preview
  switch. The imported ids have no case there.
* **Now:** 0xE8290 is overridden in recomp_manual.c. After DOA3's body,
  `d2s_stage_work_reset` gives an imported stage outside a fight the start area, the SE
  reset, the shake and rumble resets, its Init (`d2s_take_reset`) and a load's state
  (`d2s_take_fight_start`). This happens once per preview switch, logged as
  `[D2S] stage work reset outside a fight`.
* **Rule:** a stage's draw must take `d2s_take_reset` (its Init) and, for state DOA2U
  keeps from a load, `d2s_take_fight_start`, even when its files did not change. Testing
  the load path alone misses this.

Testing:

* `DOA3_YOZTEST_LOADSHOTS=1` takes screenshots 8, 40 and 100 frames after each stage the
  reel loads.
* `DOA3_YOZTEST_SCROLL=n` sets the frames between the cursor's presses (30).
* `DOA3_YOZTEST_BACK=n` moves n rows past the test stage and back, so the reel shows it
  again.

### 26.6b Render states around a draw: draw now, not queued (2026-12-12)

DOA2U's `DrawObjectEx(obj, flags, a)` picks a routing row from `flags >> 8`
(`0x7B0288 + row * 0x20`, one route per material alpha word). Route 0 draws the
material at once; 1 / 3 / 4 queue it. Row 7 (flags 0x700) is all route 0: the whole object
is drawn under the states set around the call. DOA3's 0x17D900 (`d2s_draw_stage_object`,
`d2s_draw_opaque`) draws only alpha word 0 at once and queues 1-3 to the flush. So when a
DOA2U draw is wrapped in a render state (ZBias, a blend, a stencil) and the call is
0x700, port it with `d2s_draw_now` (0x17DF00, every material at once). Otherwise the
queued parts are drawn after the state is put back. Miyama winter's mode-8 scenery
z-fought this way.

### 26.6d See-through parts and the fighters' hair (2026-12-23)

Hair is in the depth-sorted list, in both games, and writes depth on its near-invisible
edges. Anything see-through that is drawn later is refused there, so the hair gets an
outline in which that layer is missing (Aquarium: the water and the glass around Christie).
DOA2U draws most see-through scenery before the hair. The ports had queued all of it in the
last list.

| DOA2U (DrawObjectEx 0x288E40, row `flags >> 8 & 7` of 0x7B0288) | Port |
|---|---|
| 0x700: there and then | `d2s_draw_ex(id, 0x700, a)` |
| 0x288C00(.., 0x702): there and then too | `d2s_draw_ex(id, 0x700, a)` |
| 0x100: list 1, before the hair | `d2s_draw_ex(id, 0x100, a)` (DOA3's stage list 0xC58A90) |
| 0x400: list 4, after the hair | `d2s_draw_ex(id, 0x400, a)` or `d2s_draw_alpha` |
| DrawObjectIfVisible | `d2s_draw_alpha` |
| Extra effect slot n | `d2s_extra_effect(n, fn)`, registered from the draw each frame |

* `d2s_draw_ex_obj` takes an object address instead of an id.
* **0x700 and 0x702 scenery in layers** (Safari, 2026-12-24). With `d2s_draw_opaque`, the
  blended parts of the near ground and the far ground wait in the queue, and the near
  ground's soft edges can blend over the empty background: black outlines along the ground.
  Drawn on the spot in DOA2U's order they are right. Aquarium, Burai Zenin, Demon's Church,
  Great Wall and the StageFx engine still use the stage draw for 0x702. No such edges have
  been seen there; look here first if one shows.
* A port that runs one of DOA2U's slots inside its own draw marks it with
  `d2s_draw_slot(n)` and ends with `d2s_draw_slot(-1)`. Slots 0 and 1 come before the hair,
  2-5 after it, whatever the flags. Without the marker, a slot 3 effect drawn "now" would
  land before the fighters.
* **Never queue from the `late` hook.** It runs after the last list, so a `d2s_draw_alpha`
  there is lost. Demon's Church's sky glow, window glows and light shafts, Opera's stage
  front, and Danger Zone's panel lights and explosion were never drawn for that reason. In
  `late`, only draw at once or run a list of your own.
* `DOA3_YOZ_DEBUG=0x40000000` puts the old order back, for a before / after pair.

### 26.6c Full-screen flash quads (2026-12-12)

DOA2U draws its screen flashes on `BuildCameraFacingQuadMatrix` 0x14A8A0. The quad sits
0.301 in front of the eye, is turned by the camera's yaw, pitch and roll, and is scaled
by sin(fov / 2) times a fixed size (Burai Zenin 75 x 48, Miyama 75 x 55). Those sizes
fit DOA2U's 4:3 picture, FOV and near plane. Under DOA3's camera they leave parts of
the screen bare. Don't port the sizes. Use `d2s_screen_quad(obj)`, which sets `d2s_w`
from DOA3's own matrices:

* the orientation comes from the view matrix's axes, so roll is included;
* the depth is twice the near plane, and at least 0.301;
* the scale is depth / P11 and depth / P22, times 1.25, over the object's half extent.

Then set the blend and draw as before.

### 26.7b State left behind by a stage change (2026-12-23)

`DOA3_YOZTEST_STATES=1` checks it. As each stage's draw begins, DOA3's own stages included,
the renderer's registers and the game's memory (0x1E0000-0xC60000) are kept per stage. When a
stage comes back after another one, everything that differs is logged as `[STATES]`, less what
changed by itself while the stage was on screen. The stage sounds still playing are logged too.
The full reel, about a minute:

`DOA3_AUTOPAD=1 DOA3_SINGLE_WINDOW=0 DOA3_YOZAKURA_STORY=1 DOA3_YOZAKURA_SHOTS=999 DOA3_YOZTEST_STAGE=58 DOA3_YOZTEST_MODE=7 DOA3_YOZTEST_STATES=1 DOA3_YOZTEST_BACK=30 DOA3_YOZTEST_SCROLL=50 timeout 62 ./DOA3.exe`

Point-sprite sizes, unused lights and D3D's texture-stage cache differ harmlessly: whoever uses
them sets them. The memory count is large because of buffers and animation; look for addresses
the stage code writes.

What it and a read of every port found:

* **The renderer took any untextured draw for a shadow** while the fighters' shadows' black
  TEXTUREFACTOR was still set, and painted it solid. Burai Zenin's rain was light only because
  a faded object happened to be drawn after the shadows. It now needs the combiner to read the
  factor (nv2a_pgraph_d3d11.c).
* **The no-depth mark on added objects** (11.3) was never taken off, so an object kept it for
  the rest of its load, however it was drawn next. `d2s_late` undoes it each frame.
* **Ray House's swapping panels and scenery fades** carried over into the next fight on the
  same copy (`d2s_take_fight_start` now resets them).
* **A multi-area transition** left pending by quitting the fight was taken by the next fight's
  first floor setup (`d2s_tiers_cancel`, from the menus).

**Rules.** An effect sets every state it depends on, and never counts on the draw before it. A
change to an object the stage does not own (0x599078's common objects, efc0.xpr) lasts one
frame. State DOA2U gives at a load is a fight's: take `d2s_take_fight_start`.

### 26.7 Fighter shadows by DOA2U's stage row (rollback.495)

Imported stages showed near-solid shadows. The cause was DOA3's shadow-opacity function.

* **DOA3:** the shadow pass (DrawFighterShadowPass 0x50F30, CheckFighterShadowPass
  0x50FA0) gets its opacity from ComputeStageShadowOpacity 0x51150. That is a switch by
  stage id, and its default eases 0x587E68 toward 200 of 255. Every imported id lands
  on the default; DOA3's own stages use 0x3C-0x96. 0x587E68 is the texture factor's
  alpha over the stencil volumes, black blended SRCALPHA / INVSRCALPHA, and the pass
  draws only while it is below 0xFD.
* **DOA3's light:** comes from the stage's g_adwStageDrawParams pair via 0x51080, into
  0x587E7C..84. The projection (0x51790) is `x - Lx*h`, `z - Lz*h`.
* **DOA2U:** StageWorkReset's ApplyStageShadowDirection 0x14C430 reads
  `0x6E29E8 + id * 0x14 = {direction xyz, 0, f}`.
  * The direction is normalised and its elevation held to at least 35 degrees (0x62220).
    There are no shadows when y <= 0.
  * `0x6548F8 = (1 - f) * 255`. Its complement is the texture factor's alpha (0x62640),
    so the opacity is f, and DOA2U draws while 0x6548F8 is below 0xF1.
  * The projection (CalculateFighterShadowPoints 0x62920) is `x + Dx*h`, `z + Dz*h`.
* **Now:** 0x51150 is overridden (recomp_manual.c). After DOA3's body, `d2s_shadow`
  sets an imported stage's values, using the variant's DOA2U id:
  * opacity = `255 - (1 - f) * 255`, written to 0x587E68 and returned in EAX;
  * `Lx = -Dx`, `Lz = -Dz`. DOA3's Ly, the volume's depth axis at 0x587EB0, is kept.
  * Where DOA2U draws none, the opacity is 0xFF, so DOA3 skips the pass.
* **Values:** opacity is mostly 52-103 of 255 (Koku An 20, Demon's Church 115).
  Yozakura's is 64, against the 200 it had before.
* **Testing:** `DOA3_D2S_SHADOWTEST=n` forces the opacity. The log line is
  `[TAG] shadows: DOA2U row ..`.

## 27. Tag jump-ins and danger-wall hits (rollback.492)

### 27.1 The Tag jump-in point

A mid-fight tag change makes the incoming fighter jump in from off the ring. DOA3 and
DOA2U use the same rule. Only the data differs.

| Step | DOA3 | DOA2U |
|---|---|---|
| Pending tag changes (bits 0x598B26): swap in the partner, start the jump | `ProcessPendingTagChanges` 0xB2850 -> `StartTagJumpIn` 0xB22D0 (move 0x3B; move 0 without a point) | 0x10BD70's callers |
| Aim from the opponent P: angle = atan(P) ± ((\|P\| / radius) * 16384 + 8192), candidate P + 2 (sin, cos); target at 0x5CE8CC + id * 16 | `CalculateTagJumpInAim` 0xB2460 | `CalculateTagJumpInAim` 0x10BD70 |
| The stage's radius (default 10.0) | `GetTagJumpInRadius` 0xB2580 | `GetTagJumpInRadius` 0x108810 |
| The stage point nearest the candidate (with a side alternation) | `SelectTagJumpInPoint` 0xB25C0 | `SelectTagJumpInPoint` 0x108870 |
| No row or no points: 0.6 outside the nearest wall, floor + 3 | `ComputeTagJumpInWallFallback` 0xB2750 (types >= 8) | 0x10BC40 (types >= 0xF) |
| The rows `{int stage id, float radius, points *, int count}`, up to a negative id; points are 16 bytes `{x, y, z, pad}` | `g_abTagJumpInRows` 0x21F9A0 (0x3B, 0x3D, 0x3E, 0x41, 0x48) | `g_abTagJumpInRows` 0x6AD790 (0x09, 0x33, 0x36, 0x37, 0x38) |

An imported id has no row in DOA3's table, so every jump-in used the wall fallback.
The start was 0.6 outside the nearest wall at floor + 3; on Cyclotron that is outside
the barrier.

`tag_jumpins()` in d2s.c runs at boot after `stage_envs()`. It copies DOA3's rows into
the high heap and adds one row for each imported stage that has a row in DOA2U's table,
under the stage's DOA3 id: DOA2U's radius, and its points copied from DOA2.xbe. The two
readers' literal 0x21F9A0 is now `g_tag_jumpins` (gen hand edits in recomp_0003.c, at
0xB2580 and 0xB25C0). A new Tag stage needs nothing more: if DOA2U has a row for it, the
row is found by `doa2u_id`. The boot log line is
`[CYCLOTRON] tag jump-in: DOA2U's row (stage 0x38), radius 5.80, 18 point(s)`.

Host test (Tag, mode 3, Cyclotron): the jump-ins start at DOA2U's points, for example
(7.90, 6.80, 0.00) and (1.00, 5.30, 6.80), where the wall fallback had given
(2.36, 3.93, 6.57).

### 27.2 Danger-wall hits: state 4 on DOA2U's danger group

**The rule.** DOA2U and DOA3 both have it:

* **DOA2U.** `ClassifyWallSplatOnWallHit` 0x103E30 gives WallSplatState 4 for any
  triggered splat on a fall-over wall (0x14 / 0x15 / 0x26). `ProcessWallSplatAndSlamEffects`
  0x107B60 keeps that state only on two kinds of stage:
  * the fall-over stages (0x101B80);
  * the danger-wall group `FUN_00101B10`: 2, 9, 0xD, 0x14, 0x18, 0x1F, 0x21, 0x25, 0x29,
    0x2A, 0x31, 0x33, 0x38, and 5 in SubStageID 1.
* **DOA3.** `ClassifyWallSplatOnWallHit` 0xA8EC0 gives state 4 on 0xC / 0xD / 0x18 walls
  only for stages that `CheckStageFallOverAllowed` 0xABAE0 approves. Its own Danger Zone,
  0x3D, is one of them.

**State 4 is not always a fall.** It becomes the over-the-wall fall only where
`StartWallSplatReactions` 0xA7990 has a fall case: Lorelei, DOATEC inside in mode 0,
Azuchi castle, and 0x13. Everywhere else it is the danger-wall hit: the splat, plus the
extra damage from 0x2D3B60. That table's row at the default danger level (2) is
{0.1601, 4, 10, 10}, DOA2U's values (0x6A8020).

**What was wrong.** The imported stages were approved in 0xABAE0 only for DOA2U's
fall-over group (`d2s_fall_over_stage`). The 0xA8B10 hand edits kept state 4 and
GroundSlamType 2 for the danger group (`d2s_danger_stage`), but state 4 never arose.
So stage code that polls `Player +0x40 == 4` never fired:

* Cyclotron's electrical event (`detect`: the lightning, sparks, force field, the
  SEs 462-465, the glow and the fog flash);
* Danger Zone's panel explosions.

The only path left was a slam into the wall (GroundSlamType 2), which is rare.

**The fix (rollback.492).** The 0xABAE0 override (recomp_manual.c) also approves the
current imported stage when DOA2U's danger group has it (`d2s_danger_stage_id`). Host
test: Cyclotron had 17 wall events in 4 minutes of CPU fights, and none before.

**For a new stage:**

* **In the danger group.** Map its fall-over walls (0x14 / 0x15 / 0x26) to 0xC (or
  0x18), and the danger-wall hit is DOA3's own: your stage code polls state 4.
* **The converter does it for every danger-group stage (2026-12-20).** On a stage in
  `doa2u_danger_group` (doa2u_stage.c; `d2s_danger_stage` asks the same list), a full
  fall-over wall (0x14 / 0x15 / 0x26) that would come out as DOA3's plain wall 10 is
  written as 0xC. A low cut piece stays DOA3's low wall 0x14. The boot log says
  `[RAYHOUSE] area 0: 4 wall piece(s) DOA2U fall-over -> DOA3 danger wall 0xC`. This
  changed Ray House (it was option B, 0x14 -> 10), the full part of Biolab's
  electrified walls, and Crimson's lower stage. They now get DOA2U's state 4 with
  its danger damage: DOA2U's StartWallSplatReactions 0x107550 sets 0xDF38C8 from
  0x6A8020 on state 4 for every stage that keeps it without a fall.
  * Before, Ray House's breaks guessed the wall from a plain splat: the DOA2U wall
    nearest the fighter within 1.5. A splat into a fixture wall beside a ring wall
    broke it; a splat whose nearest point was further did not (the user: "the walls
    are missing a hit sound effect, and some wall hits that shouldn't trigger it do").
  * `D2S_EV_SLAM_WALL` is every wall's slam: its latch (rollback.488) is set before
    0xA8B10 decides. A stage that reacts to DOA2U's kept slam 2 asks
    `d2s_slam_wall_kept2u(f)` (DOA2U's 0x105030: the nearest wall, at any distance, is
    0x14 / 0x15 / 0x26). Ray House and Biolab do. "Nearest" is DOA2U's own rule
    (QueryNearestWall 0x145750, query type 3): only walls of a type over 0xE that are not
    0xFE count, and a tie goes to the higher type. `doa2u_stage_wall_nearest2u` does it.
    Use it, not `doa2u_stage_wall_type2u` (every wall within a radius), wherever DOA2U
    asks FindNearestWallForFighter 0x146230.
* **Stage code that reacts to DOA2U's state 4.** Either:
  * map the walls as above and poll `Player +0x40 == 4`; or
  * keep a non-danger type and treat `D2S_EV_SPLAT` with `wall2u` in
    {0x14, 0x15, 0x26} as DOA2U's state 4.
* Unmapped DOA2U wall types pass through the converter unchanged. A DOA2U 0x18 wall on
  a danger-group stage would now give state 4, so map it if it is not a danger wall.

**Which stage reacts to what** (DOA2U's hooks, for the audit of a new port):

| DOA2U hook | Stages | Port |
|---|---|---|
| `FUN_0014A380`, the wall / slam event (from 0x107B60) | Aerial Gardens, White Storm lower, Crimson, Opera, Burning Opera, Demon's Church, Miyama, Dragon Hill, Biolab, Shrine, Safari, Great Wall, Downtown, Suspension Bridge | `GuestStage.event` on DOA3's state edges (`events_frame`) |
| The slam-3 splat flag 0xDF3A78 (`FUN_001021E0`) | Yozakura (SE 0xF8), Crimson top / lower, Great Wall, Shrine, Aerial Gardens (0x14F2F0, 0x1569A0) | `splat_rec` / `splat_pick` on DOA3's splat edge (`se_splats`), or the stage's own poll |
| The stage's own poll of state 4 / GroundSlamType 2 / the wall-throw flag | Cyclotron (0x2370D0), Danger Zone (0x17FD00), Ray House (0x1D0200), Aquarium (0x224EB0: state 1) | the stage's file; needs this section's approval, or the `D2S_EV_SPLAT` conversion |
| The head-hit hook 0x14A490 | Island, Crimson lower | `GuestStage.head_hit` |

### 27.3 The danger-KO flag

DOA2U's stage code sets **0x87D22C = 2** while a danger effect is up (Cyclotron's
lightning, sparks and force field; Danger Zone's panel explosions; Biolab's flashes and
arc glow; Ray House's particles; 0x261F80). 0x14C280 clears it at the start of each
stage frame. A KO while it is set gets the danger KO:

* 0xA9D70: a slow motion (three extra vblank waits a frame) and a zoom-blur screen
  layer (0xA9BC0 with pattern 0x67C384, scale 1.02);
* 0xB6640 / 0xB8E90: the KO / GREAT text starts at scale 1 instead of 4.

DOA3 has the same mechanism: **0x5A25DC = 2**, cleared each frame by 0xE8180 and set by
X-Octagon's electrified walls (0x144660) and DOA3's Danger Zone (0x10E580). Its readers
are 0x6BDD0 (0xA9D70's twin) and 0x566E0 (0xB6640's twin). An imported stage sets
`d2s_danger_ko()` (d2s.c) at DOA2U's conditions, in its draw (as DOA3's stages do).
Done (rollback.493):

* Cyclotron: lightning 0xE45480 > 0x1E, sparks 0xE42B78 > 0x1E, force field 0xE45184 > 0x50;
* Danger Zone: a panel blowing up, and while its timer is above 0x3C (0x188D90);
* Biolab: flashes A / B drawn (0x172CD0 / 0x172FF0), shock arcs alive (0x173170);
* Ray House: an eye-relative particle drawn (0x1CBB30).

Crimson's lower stage sets it in 0x261F80; Crimson has no port yet (CRIMSON_PORT.md).

## 28. Replays (2026-12-22): how an imported stage takes part

The user's report of 2026-12-22: the imported stages did not behave correctly in replays.
The cause was in the core and hit every stage: `d2s_replay_save` hung on DOA3 0x104090,
which is **Lorelei's** replay writer (its windows' bits into record +0x50..+0x68), called
only from Lorelei's update 0xFEA30 (DrawCurrentStage case 0x34). It never ran for an imported
stage, so no stage's `replay` hook had a record, and every replay showed the end of the
round's state. Every new stage must follow this section.

### 28.1 What DOA2U does (DOA2.xbe)

* **The reset at the replay's start.** ResetStageFrameFlags 0x14C280 sets StageWork +0x87
  (the stage's round reset) when the battle state turns to INTRO or REPLAY, and again when
  playback jumps to its newest record (0x8A7BE1 with 0x8A7C92). What a stage does on +0x87 is
  its own: Koku An resets its panels and snowman, Miyama winter its deformation and spray,
  Yozakura its bone history and kicked petals (FUN_001E6E00), Aquarium only stops three SEs
  (its Init runs from StageWorkReset 0x14C4A0 alone, so its fish and cables carry on). Read
  your stage's +0x87 code: the core raises the port's reset at the replay's start, and a
  stage whose DOA2U code does less there skips the rest while `d2s_replay()`.
* **The record.** Each stage keeps its own fight state in the replay record (ReplayDataPtr
  while recording, DAT_008A7EDC the played one: bytes +0x44 on). Examples:
  SyncKokuAnPanelStates 0x1EB0D0, SyncKokuAnPropState 0x1EF8D0, ProcessKokuAnAreaState
  0x1EE850, RayHouse_ReplaySyncStageState 0x1D2B60, Island_SyncPropStatesWithReplay 0x16B530,
  Aquarium_ReplaySyncWallHits 0x225A70, Cyclotron_ApplyReplayOrNetState 0x23A930. In
  playback a broken thing the record has whole is reset, and a recorded *pending* event is
  run again (a panel break with its debris), while live-only detection is gated on
  Stage_IsLiveBattleNotReplay 0x14F0A0. Stage_IsReplayPlayback 0x18E360 is its replay test.
* **Playback flags** (FUN_000E76F0): 0x8A7BE1 the played index jumped ahead, 0x8A7ED4 the
  replay runs backwards, 0x8A7C92 the newest record is played.

### 28.2 What the core does

* **Save**: `d2s_replay_save` from `d2s_draw_current`, once a live frame, after the stage's
  update: `replay(bytes, 0)`, `D2S_REPLAY_BYTES` (32) a record.
* **Play**: `d2s_replay_load` after ReplayPlayFrame 0x99D00 (game logic, before the stage's
  draw): the multi-area stages' area, then `replay(bytes, 1)`.
* **Start**: at the replay's first played frame the core raises the stage's reset
  (`d2s_take_reset`), its SE records, shake and rumble (`replay_start`): DOA2U's +0x87. That
  is not DOA2U's Init (StageWorkReset 0x14C4A0 runs Init on a load or slot change only): a
  stage that takes the reset while `d2s_replay()` runs only what its DOA2U code does on +0x87
  (Koku An: debris, snowman, spray; Miyama: per season; Aquarium: nothing but SEs). Not the
  walls: they are fight state until the next round.
* **Floor setup**: ReplayApplyStageState 0x9A250 re-runs SetupFloorAndWalls when a record's
  bank or tier differs; `d2s_after_floor` puts the area's ground in and resets nothing then.
* Stage SEs are off in replays (0x596AA5, DOA3's rule; DOA2U plays them in a forward replay,
  TriggerStageSERecord 0x26A730, but the port follows DOA3); `d2s_time_step()` gives the replay's speed and
  direction (below 0 while rewinding).

### 28.3 Writing the stage's hook: the pitfalls met on Koku An and Yozakura

1. **A record repeats.** The replay ramps from half speed, so one record is played on two
   frames. Applying it twice must not fire a one-shot effect twice (Koku An ignores a
   byte-identical record).
2. **An event and its result share a record.** The save runs after the update, so a hit and
   the break it causes are in one record, and the replay's first record may show a break that
   happened before the replay's window. Do not fire the event again from the record: keep
   what rebuilds it (the random state at the event, the steps since, its direction) and
   rebuild it to the record's step (Koku An's snowman: bytes 14-27; Yozakura's shower). A
   break from before the window then lies where it fell instead of being thrown again.
3. **Record-driven effects step with the records**, not with every draw: otherwise the
   next record looks behind and forces a rebuild every frame.
4. **No live detection and no writes to the fighters in playback.** Hits, splats, falls and
   their side effects come from the records; anything that pushes a fighter (Koku An's fall
   edges) is off.
5. **Rewinds** (`d2s_time_step() < 0`) rebuild; DOA2U clears transient particles while
   going backwards (0x8A7ED4), so do the same.
6. **Keep a guest change idempotent.** A replay can redo an event after a rewind: a wall
   retype kept for the round's restore must not be kept twice (Koku An's `panel_wall`).
7. **The Init runs after the first record arrived.** If the Init clears the stage's
   replay buffer, the first frame is lost; that is acceptable, anything worse is not.

### 28.4 Testing

`DOA3_YOZAKURA_STORY=1` logs `[stage] the KO replay starts` and, twice a second, the played
record (`replay: record ... kept` / `not kept`): "not kept" on every line means the save is not
running. Fight a round that breaks something both early (before the replay's last 4 s) and
late, let the replay run slowed, and rewind it; the stage must show each frame's state and be
as at the KO afterwards.

## 29. Offscreen buffers, screen passes and bloom (2026-12-23)

The user's rule: every offscreen buffer and every screen pass follows the
**Reflection resolution** setting, on every stage, DOA3's own included; and a dip switch
turns the bloom on or off.

### 29.1 Size: one rule for all

* A buffer's host size is its **Xbox size x Reflection resolution** (1, 2, 4 or 8; halved
  until no side passes 4096). `d3d8_OffscreenScaledSize` (d3d8_device.c) is the only place
  that works it out.
* It covers:

  | Buffer or pass | Xbox size | Where |
  |---|---|---|
  | Every guest render target: DOA3's reflections and shadows, `d2s_mirror.c`'s mirrors, `d2s_rwater` | the guest surface's | `nv_sync_render_target` (nv2a_pgraph_d3d11.c) |
  | DOA2U's shimmer | params 1 / 2 of its config: 360 x 480, 360 x 240, 256 x 256 | `d3d8_shimmer_capture` (d3d8_post_glow.c) |
  | DOA2U's bloom | 1440 / div x 480 / div, then the two halvings | `d3d8_post_glow_div` (d3d8_post_glow.c) |

* Before this, a guest target 512 or more wide took the back buffer's size, unless a mirror
  registered itself (`nv2a_scaled_target`, now gone), the shimmer always had the frame's
  size and the bloom a fixed one. So at 1x a full-width reflection such as Azuchi's is now
  the Xbox's 720 x 480, softer than before; 4x or 8x sharpens it.
* Not offscreen buffers, so not scaled by it: the frame itself, and the host's copies of it
  that stand for the Xbox's flip buffers (`g_fbcopy`, `g_prevframe`: Omega's after-image).
  They follow Internal resolution. Movies, screenshots and the menus are the host's own.
* **A new effect with a buffer of its own** gives the host its Xbox size and calls
  `d3d8_OffscreenScaledSize`. A guest render target needs nothing.
* **A pass whose taps are counted in texels** (a blur) keeps them at the Xbox's distance on
  screen: scale the offsets with the buffer, and average the texels each of the Xbox's taps
  covered. Otherwise a higher setting narrows the blur and changes its strength. The
  bloom's `blur` shader is the example.

### 29.2 Bloom

* One shared pass, `d2s_fx_glow(threshold, tfactor, div)`, with DOA2U's own values per stage
  (each port document's "Offscreen buffers and bloom" lists them). Never tune them by eye.
* The targets are DOA2U's: its fights draw a 1440 x 480 frame (2x supersampled across, mode
  0xE65948 = 1), and the bright pass filters with GAUSSIANCUBIC.
* **Dip switch** `DIP_2U_BLOOM` (`Bloom2U`, "Bloom on DOA2U's stages"): on by default, the
  one switch that is, because it is DOA2U's own look. Off, `d3d8_post_glow_div` returns
  before it draws and its targets are released. Stage code does not test it.
* Still without their bloom: Biolab (rect), Danger Zone and Demon's Church's lower stage
  (drawn-in scene), and Crimson's lower stage. Opera's `late` was wired on 2026-12-23.
