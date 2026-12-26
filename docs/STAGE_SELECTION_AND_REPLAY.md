# Stage selection, automatic picks, the flyby reel and replays (shared machinery for imported stages)

Research spec for the parts of DOA3 that every imported DOA2U stage must plug
into: guide rules 8 (the stage is offered everywhere DOA3 offers its own stages
of the same category) and 10 (replays show the stage as it was during the
fight), and guide sections 5, 9 and 10. All addresses are DOA3 (Default.xbe)
unless marked "DOA2U". Ghidra names given here were written to Default.xbe by
this research (see the end).

Status legend for Yozakura (0x58) and Koku An (0x57): **meets**, **fails**,
**unknown**.

| Topic | Yozakura 0x58 | Koku An 0x57 |
|---|---|---|
| 1. Stage Select, singles list | meets | meets |
| 1. Stage Select, Tag / Team list | fails (not listed) | fails (not listed) |
| 2. Random on Stage Select (singles) | meets | meets |
| 2. Random on Stage Select (Tag / Team) | fails | fails |
| 2. Rematch re-roll (GetNextFightStage) | fails | fails |
| 3. Story / Time Attack / Tag Battle / CPU-vs-CPU / attract pools | fails | fails |
| 3. Survival (fixed Danger Zone, no pool) | n/a (nothing to add) | n/a |
| 4. Flyby reel: no fades, no fight-only effects | fails (fades run) | fails / unknown (near-plane fades, set 3 missing, fight-only updates run) |
| 5. Replays (rule 10) | fails (blossom shower, ripples, petals show end state) | fails (panels, debris, snowman, deformation, area reset) |
| 6. Stage id capacity / tier slots | **bug**: both ids hit the tier-partner table out of range (see 6.2) | same |

---

## 1. Stage Select lists

### 1.1 Findings

- **InitStageList 0xD8470** (`byte` arg) is the only caller of the list
  builder **BuildStageSelectListFromRange 0xCD620**. Two paths:
  - **Tag / Team path**: when IsTagMode (byte 0xC59866) is set or
    CurrentBattleMode (0x596A33) == 0x0A (Team Battle), the list is built
    *inline* at loc_000D8490..loc_000D84BD from the range pair at 0x29CA56
    ({start 9, count 5}) with Random (row 0x0E) appended. 0xCD620 is never
    called, so the host hook `sub_000CD620` -> `d2s_stage_list()`
    (recomp_manual.c:4706, d2s.c:862) never sees the Tag list.
    Generated copies: recomp_0003.c `sub_000D8470_gen`, `sub_000D8490`,
    `sub_000D84BD`.
  - **Singles path**: 0xCD620(2) builds rows 0..13 from the range pair
    {0, 0x0E} and appends Random. All 14 DOA3 stages are in it, Tag stages
    included.
- Range table **g_abStageListRanges 0x29CA54**: byte pairs {start, count}:
  {0, 9}, {9, 5}, {0, 0x0E}.
- Output: **g_abStageSelectOrder 0x9B76C4** (row numbers, one per carousel
  position), length byte **0x29CA5A** (and AL on return). Free space up to
  0x9B7740 (124 bytes) before the next labelled data.
- Common tail **loc_000D84BD**: `doa3_stage_initial_cursor` (recomp_manual.c:
  4622, the Random-default dip, caps at 32), then **0xD8060** (carousel
  setup: edx = length, esi 0x9B78B0, push 5 / 0x71). 0xD8060 uses only the
  length.
- DOA3 rows **0x29C960** (15 x 16 bytes; relocated through `g_stage_rows`):
  rows 0-8 are singles-only stages (0x37, 0x3A Forest, 0x38/0x47 Beach
  variants, 0x3F, 0x44, 0x35, 0x36, 0x46, 0x34), rows 9-13 are the Tag
  stages (0x3D, 0x41, 0x3E, 0x48, 0x3B) which appear in both lists, row 0x0E
  is Random (flag 1, ids 0xFF). Row +1..+3 = stage id per variant, +0xC flags.
- Row readers: 0xCD670 (row pointer), 0xCD700 (row id by variant), 0xCD760 /
  0xCD790 (has variants; only for row < 0x0F), 0xD4C30 (random-flag
  preview), **ConfirmStageSelectAndStartBattle 0xD5570**, 0xD65A0 (mode setup,
  Team; host wrapper exists), draw code near 0xD2862 (variant arrows, skips
  rows > 0x0E).
- Modes that reach Stage Select (switch in 0xD5570): Versus, Sparring single
  and tag, Team Battle (Tag list), Watch single and tag; Story, Time Attack,
  Survival and Tag Battle only when both fighters are human. State+0x1D4 == 3
  skips it.

### 1.2 Blocker: the per-position variant array is 16 bytes

The variant chosen at each carousel position is kept at **0x9B79C0 +
position** (Stage Select state base 0x9B79C0; cursor at state+0x1EA =
0x9B7BAA). It is read at **0xD587C** (`SET_LO8(ebx, MEM8(ecx + edi))`) and
used as `row[1 + variant]`. Only 16 bytes are reserved: state+0x10 starts the
0x38-byte player blocks. Positions >= 0x10 read player data as the variant.
Today Yozakura is position 14 and Koku An position 15 in the singles list, so
both work; **a third imported singles stage reads garbage** and picks a wrong
(or 0xFF) stage id. The same index is used by the variant arrows (near
0xD2862) and the random preview 0xD4C30.

### 1.3 Current state

- Singles list: **meets** for both (inserted before Random by
  `d2s_stage_list`, dip-switch gated).
- Tag / Team list: **fails** for both. Whether they *should* be there is a
  category question: guide 10 / rule 8 says "as DOA2U offers it". DOA2U's own
  category per stage is in YOZAKURA_PORT.md / KOKUAN_PORT.md; the shared core
  needs a per-stage category field either way.

### 1.4 Plan

1. Add `uint8_t category` to `GuestStage` (doa2u_stage.c `k_stage`):
   bit 0 singles, bit 1 Tag.
2. Generalise `d2s_stage_list()` to detect which list was built from its first
   entry (0 = singles, 9 = Tag) and insert rows of the matching category
   before the trailing Random (0x0E). Keep the cap.
3. Move the hook from `sub_000CD620` to the common tail: a
   `/* rollback.N */` call at the head of loc_000D84BD in
   `sub_000D8470_gen` and in the two copies `sub_000D8490` / `sub_000D84BD`
   (recomp_0003.c). Remove the CD620 override so the singles list is not
   extended twice.
4. Variant array: `/* rollback.N */` gen edit at 0xD587C (and the arrow draw
   near 0xD2862, 0xD4C30) to use variant 0 when the row > 0x0E (imported rows
   have one variant). Alternatively relocate the 16-byte array to a host
   buffer of 64 entries; the first is simpler and enough while imported stages
   have one variant each.

---

## 2. Random

### 2.1 Findings

- In 0xD5570, when state+0x22A (0x9B7BEA, "Random picked") is set:
  variant = rand() % 3 (rand = MSVC CRT 0x1B7C48), then
  **PickRandomStageListIndex 0xD4310** (ESI = StageListLength - 1) draws
  rand % count over the *shown* carousel positions, avoiding a 5-entry
  history at 0x29BA64 (int[5], counter 0xC590F8). Stage = row[1 + variant]
  (variant forced in range by the row's own variant count). The
  `== 0xFFFFFFFF` check after it never fires.
- So Random on Stage Select already covers any row present in the shown list.
- Second Random path: **GetNextFightStage 0x77DC0**. When "rematch" state
  0x5A27C0 == 1 and 0x9B7BEA is set (the player had picked Random), it
  re-rolls with **PickRandomIndexNoRepeat 0x7E0F0** (rand over a count,
  no-repeat flags 0x5B13B0) from fixed tables: 0x3034D0 (15 stages, singles)
  or 0x3034B8 (5 Tag stages). Imported stages can never come out.

### 2.2 Current state

- Singles Random: **meets** (both stages are in the list it draws from).
- Tag Random: **fails** (not in the Tag list).
- Rematch re-roll: **fails** for both.

### 2.3 Plan

- Tag Random is fixed by 1.4.
- Rematch: override 0x77DC0 (see 3.3) so the re-roll draws from the relocated
  pool of the right category.

---

## 3. Automatic picks

### 3.1 Findings

**InitGameMode 0x76AC0** dispatches per mode:

| Mode | Init | Stage source |
|---|---|---|
| Story | StoryModeInit 0x76E50 | per-character table + random fill |
| Time Attack single | SetupTimeAttackSingleFights 0x772C0 | 0x7E360(8) characters, then BuildRandomStageList 0x7E430(8) on pool 0x303488 |
| Time Attack tag | SetupTimeAttackTagFights 0x776D0 | Tag pool 0x3034B8, hard-coded rand % 5, 5-byte local used flags |
| Tag Battle | SetupTagBattleFights 0x77390 | same as Time Attack tag |
| Survival | SetupSurvivalFights 0x77A70 | fixed 0x3D (Danger Zone), fill 0x3D3D3D3D |
| Sparring / Watch | SetupSparringWatchFight 0x77C10 | list[0] = g_bSelectedStage 0x5A2608 |
| Team | inline | list[0] = StageBank |
| Versus / attract | SetupVersusRandomCharacters 0x77870 | characters only |

- **Story** (0x76E50): CharacterStoryModes 0x302F88, [20][7]
  StoryModeStageDef {StartCutsceneID, ?, Unk1, Unk2, OpponentID +4,
  StageID +5, SubStageID +6, EndCutsceneID +7}, indexed via
  CharacterToStoryModeID 0x2FF868. Fight 6 is 0x49; fight 5 is usually fixed;
  0xFF entries are random. Random fill **FillStageListFromPool 0x7E290** from
  pool **0x303488** {34 35 36 37 38 3A 3F 41 44 46 47 48, 0xFF}: 12 stages,
  no Tag-only stages except 0x41 / 0x48. Used flags 0x5B1404, count 0x5B1484,
  pool pointer 0x5B1438; output **g_abStoryStageList 0x5B1440**. 0x38 and
  0x47 (Beach variants) exclude each other.
- Pool loaders: 0x7E190, 0x7E1E0, 0x7E230, BuildRandomOpponentList 0x7E360
  (characters, ESI pool), BuildRandomStageList 0x7E430 (stages, ESI = pool).
- Literal reads of 0x303488 / 0x303489: 0x76F9A, 0x7704D, 0x7708E, 0x770CF,
  0x77115, 0x7717E; DATA refs 0x76FA5 and 0x77323. Only 3 free bytes follow
  the pool (0x303495..97; 0x303498 is the character-pair table): relocation
  is required, in-place growth is not possible.
- **GetNextFightStage 0x77DC0** (called from 0x75A40 at five sites), keyed
  on 0x596A74 (0 human vs CPU, 1 two humans, 4 CPU vs CPU):
  - 0: Survival -> 0x3D; otherwise g_abStoryStageList[0x596ADC].
  - 4 (not Watch): Tag sequence **0x30E3C8** {3B 3D 3E 41 48} % 5 (index
    0x5A6946); singles sequence **0x30E3B8** (15 stages) % 0x0F (index
    0x5A6985).
  - 1: Tag: if 0x59301B == 0 (stage not chosen on Stage Select; 0xD5570 sets
    it to 1) cycles 0x3034B8 (index 0x5A270C); rematch Random re-rolls via
    0x7E0F0. Singles: cycles **0x3034D0** (index 0x596A85, wraps at 0x0E);
    rematch Random via 0x7E0F0; if the other player's flag 0x59C5BC[...] is
    set -> 0x3D.
  - Team: cycles 0x3034B8 (index 0x5A27B8) or random. Watch keeps the stage.
  - Inline copy for the sound-bank pre-queue in 0x72F50 at 0x73360-0x733E1
    (calls 0x7C0A0); 0x7D7B0 resets the indexes.
- **Attract**: g_abAttractDemoStages **0x30E3A8** (15 stages) % 0x0F, counter
  0x5C93DC, in **NextAttractDemoStage 0x530E0** and inline in 0x537A0
  (0x5380B). 0x537A0 also calls PickStageSelectCameraScript 0x53110 for the
  attract flyby. 0x7D010 (from 0x53680) reads 0x30E3B8.

### 3.2 Current state

**2026-12-20: done for the random picks** (d2s.c "the random picks",
recomp_manual.c overrides). The imported stages a random pick may give are
the ones on the Stage Select lists (`stage_lists`): a stage DOA2U never
offered for Tag never comes out of a Tag pick, and a stage off the lists
(the multi-tier stages not let through yet, Danger Zone, Biolab) never comes out at all. Each
draw is uniform over DOA3's pool plus those stages, with the game's rand()
0x1B7C48, so replays and peers draw the same:

- Story's random fights and Time Attack single: FillStageListFromPool
  0x7E290 is overridden while its pool is 0x303488. DOA3's used flags and
  its Beach 0x38 / 0x47 exclusion are kept.
- Tag Battle and Time Attack Tag: after 0x77390 / 0x776D0 drew their five
  fights, the five are drawn again, distinct, from the Tag pool 0x3034B8
  plus the imported Tag stages.
- Rematch Random re-roll (GetNextFightStage 0x77DC0): PickRandomIndexNoRepeat
  0x7E0F0 records the table's count. DOA3's pick then stands with DOA3's
  share of the chances; otherwise the result is an imported stage of the
  same list, never the one just played.

Not changed, because these are fixed sequences rather than random draws: the
two-human cycling of 0x3034D0, CPU-vs-CPU 0x30E3B8 / 0x30E3C8, the attract
reel 0x30E3A8, and Survival (always Danger Zone).

Before 2026-12-20:


Yozakura and Koku An are in **none** of these pools: Story random fights,
Time Attack, Tag Battle, CPU-vs-CPU, rematch cycling and attract all
**fail** rule 8. Survival has no pool (DOA3 always plays Danger Zone), so by
the category rule nothing needs adding; flag to the user if they want
imported stages there.

### 3.3 Plan

All pool lists are built at run time from `k_stage` + dip switches (rule 1;
the DOA3 lists are copied from guest memory, not hard-coded in source):

1. **Story / Time Attack single** (pool 0x303488): build a host-relocated,
   0xFF-terminated copy (`g_story_pool`, ~64 bytes in a guest heap block) =
   DOA3 pool + enabled imported singles stages. Rollback-tagged gen edits
   at the six literal sites and the two DATA refs (list above) to use it.
   FillStageListFromPool / BuildRandomStageList walk to 0xFF, so no count
   changes are needed. Keep the Beach exclusion untouched.
2. **Time Attack tag / Tag Battle** (0x776D0 / 0x77390): hard-coded `% 5` and
   a 5-byte local. Post-hook: sample the entry condition (0x596ADC == 0 &&
   0x598B25 == 1) *before* calling the `_gen`, then refill
   g_abStoryStageList[0..4] with guest rand (0x1B7C48) over Tag pool + Tag
   imports, no repeats. Only for stages whose category has bit 1.
3. **GetNextFightStage 0x77DC0**: override (`sub_00077DC0_gen` kept) for the
   three table paths: relocate 0x3034D0 / 0x30E3B8 / 0x30E3C8 to host-built
   lists and patch the `% 0x0F`, `% 5` and the 0x0E wrap to the list lengths
   (rollback-tagged constant edits in gen). Same edit in the inline copy
   0x73360-0x733E1. The rematch re-roll (0x7E0F0) takes the count in a
   register: pass the new length.
4. **Attract**: relocate 0x30E3A8 and edit the `% 0x0F` in 0x530E0 and
   0x5380B. Imported stages also need a flyby script for the attract reel
   (0x53110 picks one per stage; see topic 4).
5. Add a `d2s_pool_build()` in d2s.c called after dip switches load and on
   any dip change; it writes all relocated lists.

---

## 4. The flyby reel vs a fight

### 4.1 Findings

- Scene byte **0x598E80**: 0 none / title, 1 fight, 2 the menus' 3D scene
  (Stage Select and the attract flyby), 3 cutscene / demo, 4 seen. Writers:
  0x87420..., 0x88000, 0x529A0, 0x52E00.
- Stage Select = scene 2 with menu state 0x5A262A in {1, 9} (DOA3's own guard
  in 0xE8900). d2s.c already encodes this as `se_allowed`.
- Camera: Cameras 0x4DAE90 (struct 0xC80; Enabled +0xABC, CameraMode
  +0xABF); current index 0x4E023E (request 0x4E023D; field 0x918 mode, 0x919
  request). Mode 3 = scripted animation (0x33F20).
  PickStageSelectCameraScript 0x53110, RollStageSelectCameraScript 0xD2B40,
  0xD3230.
- DOA3's own stage code gates fight-only work on scene != 1 (e.g. 0xEB890,
  0xEEA40) and on phase 0x596A37 != 3 (replay).
- DOA2U equivalents: IsStageSelectFlybyRunning 0x35D70 (camera in scripted
  animation on the stage's 0x63FC90 list), Stage_IsLiveBattleNotReplay
  0x14F0A0, Stage_IsReplayPlayback 0x18E360, Stage_IsReplayState 0x1B3F60.
- **DOA2U Yozakura_GetCutscenePhase 0x1E3C50** returns 0 in the main menu
  (flyby scroll), attract mode 2, title, replay or cutscene 8; 1 or 2 within
  cutscene 9; 3 otherwise. Bit 0 enables the camera-group fades, bit 1 the
  occlusion fades. **So DOA2U runs no transparency fades in its scroll.**
- DOA2U Koku An: ProcessKokuAnOcclusionFades 0x1EAD20 still runs in the
  scroll, but with no fighters only the near-plane test 0x14B5E0 can fade.
  The light set in the flyby is set 3 (0x1EA710).

### 4.2 Current state

- Yozakura: `cutscene_phase()` (yozakura.c:175) always returns 3, so group
  fades (line 199/296) and occlusion fades (line 256) run in the reel:
  **fails** the user's rule (no fading transparencies in the reel).
- Koku An: occluder fades from fighter positions plus the near-plane test run
  in the reel (`s_fade`, `s_cyl`); light set 3 is "not ported"
  (kokuan.c:2761); panels_frame, prop_update, spray, breath and
  d2s_deform_update run whenever `live && !paused`. **Fails / unknown**
  (needs a visual check once fixed).

### 4.3 Plan

1. d2s.c helpers (one place for every stage):
   - `int d2s_reel(void)`: scene 0x598E80 != 1 (2 = Stage Select / attract
     flyby; 3 = cutscene reel).
   - `int d2s_replay(void)`: phase 0x596A37 == 3 (and the long-buffer modes
     0x0E/0x0F/0x11/0x12, see 5).
   - `int d2s_live_fight(void)`: scene 1 && !d2s_replay().
2. Yozakura: `cutscene_phase()` returns 0 when `d2s_reel()` and when
   `d2s_replay()` (matches 0x1E3C50), 3 otherwise; on entering the reel snap
   fades to opaque (`s_first`).
3. Koku An: when `d2s_reel()`, hold `s_fade` / `s_cyl` at 1 (user rule:
   no fades in the reel), select light set 3 (port 0x1EA710), and skip
   panels_frame, prop_update, spray, breath and d2s_deform_update; run
   `stage_init()` once on entering the reel so a reel after a fight shows the
   unbroken stage.
4. Rule for later stages (add to the guide's checklist): every fight-only
   update is gated on `d2s_live_fight()`, every transparency fade on
   `!d2s_reel()`.

---

## 5. Replays

### 5.1 How DOA3 replays work

DOA3 **records per-frame state; it does not re-simulate the fight**.

- **ReplayFrameTick 0x98F40** (from 0x98DCA): on a phase change to 3 calls
  **ReplayBegin 0x9A060** (resets fighters, sets 0x5CD55C); on leaving 3
  calls **ReplayEndFighter 0x9A130** per fighter; in phase 3
  **ReplayPlayFrame 0x99D00**, otherwise **ReplayRecordFrame 0x99F10**.
- Ring buffer PTR 0x5A0CF0 ([1][5]): 0x250-byte records; length 0x5CD568 =
  300, or 0x6EB in modes 0x0E / 0x0F / 0x11 / 0x12. Write index 0x5CD574;
  current record pointer 0x5CD560 (0x5CD300 is a scratch record in phases
  4 / 5).
- Record header: +0 StageBankIndex, +1 0xC59862, +2 0xC59863, +3/+4 win
  counts, +5 0xFF, +6 camera mode, +0x26 0x5A25D0, +0x27 0xC59864. A DOA3
  stage stores its own state in the record from its own update: 0x104090 is
  **Lorelei's** writer (+0x50..+0x68, phases 0-2, called only from Lorelei's
  update 0xFEA30), read back in phase 3 through 0x5CD558. (Corrected
  2026-12-22: it was taken for every stage's, and the imported stages' save
  hung on it, so it never ran.)
- Playback (0x99D00): float position 0x5A2630 runs 60 -> 299 with a 0.5 -> 1
  speed ramp and can rewind while a button is held. Frame 0x59CF50 (short),
  current record 0x5CD558, next 0x5CD2EC, fraction 0x5CD23C, played index
  0x5CD554. Seek flags: 0x5CD550 (went backwards -> 0x9A230), 0x5CD235
  (jumped -> 0x9A1B0), 0x5CD240 (same frame), 0x5CD551 / 0x5CD576 (first
  frame).
- **ReplayApplyStageState 0x9A250** (non-Tag only) restores StageBankIndex and
  the tier bytes and calls SetupFloorAndWalls on a change, which runs the
  host's `d2s_after_floor()`.
- **GetFightReplayBuffer 0x99CC0**: slices of 0x2B5C0 (300 x 0x250); up to
  8 fights kept for the end-of-mode highlight reel (0x83A20, scene 3;
  0x9AFB0; DAT 0x5CD234). 0x83600 / 0x83A20 play the Story / Tag Battle demo
  reels. AllocateReplayBuffers 0x99C20.
- Round flow 0x72F50, phase 0x5B1424 / 0x596A37 (1 fight, 2 KO, 3 replay,
  4 result); the phase-3 loop is case 3 around 0x74120-0x749BA; 0xB3950 ends.
- SEs: fighter-attributed SEs are queued per fighter for the replay by
  RecordReplayFighterSoundEffect 0x9AE80 (d2s.c `play_fighter_se` already
  calls it). 0x596AA5 suppresses SEs in replay (`A_SE_OFF`).
- DOA2U does the same and keeps stage state in its records:
  RecordReplayFrame 0xE6C40, SyncKokuAnPanelStates 0x1EB0D0 (panel bits at
  record +0x46/+0x47), SyncKokuAnPropState 0x1EF8D0,
  RecordKokuAnFighterPositions 0x1EE450, ReplayKokuAnWalkwayFlakes 0x1E9920 /
  CourtyardFlakes 0x1ECAF0, ClearSnowSprayPool 0x26F290, also
  Island_SyncPropStatesWithReplay 0x16B530, WhiteStorm*_UpdateSnowVertsReplay
  0x1A4CD0 / 0x1ABEC0, Aquarium_ReplaySyncWallHits 0x225A70.

Consequence: host statics in the stage modules hold the **end-of-fight**
state when the replay starts and are not rewound. Anything that changes during
a fight is shown wrong in the replay unless the host snapshots it per frame.

### 5.1a Status (2026-12-22)

Done: the save runs in `d2s_draw_current` (5.4 step 1, at the stage's update
rather than ReplayRecordFrame), the replay's start raises the stage's round
reset as DOA2U's +0x87 (ResetStageFrameFlags 0x14C280), 5.2's reset in
`d2s_after_floor` is gone, Koku An and Yozakura have replay hooks (5.3), and
Koku An's fall edges and break detection are off in replays (5.4 step 4). The
end-of-fight reels (5.4 step 6) and DOA2U's reset on a jump to the newest record
are not done. How a stage takes part: STAGE_IMPORT_GUIDE.md section 28.

### 5.2 Shared core problems (d2s.c)

- `d2s_after_floor()` (d2s.c:892) always sets `s_se_reset = 1` and
  `s_reset[s] = 1`. 0x9A250 calls SetupFloorAndWalls during playback when the
  area / bank changes, so **a replay that crosses Koku An's fall resets the
  whole stage** (panels, prop, snow) mid-replay; for Koku An it also sets
  `s_area` from 0xC59863, which is correct.
- `d2s_draw_current()`: `live` is true during replays (`s_live_seen !=
  d2s_live_frames && MEM8(0x5A27A0) != 1`), so stage modules cannot tell a
  replay from the fight.

### 5.3 Host-statics audit

**kokuan.c** (wrong in replay unless noted):

| Static | What | In replay |
|---|---|---|
| `s_pbroken[36]`, `s_wall_mod` / `s_wall_was` / `s_nwall_mod` | panels; panel breaks retype guest walls to 0x0E | panels show the end state; re-detection (`panels_frame` reads Player+0x40 == 4 and 0x9B2694) can break them again; walls are fight-only and restored at round reset (ok) |
| `s_pend_f` / `s_pend_k` | pending break | re-triggers from replayed fighter state |
| `s_deb[2][14]` | debris | end state / re-spawned |
| `s_pc`, `s_bit`, `s_prop`, `s_broken`, `s_hit`, `s_rng` | snowman prop and pieces | end state (DOA2U syncs it, 0x1EF8D0) |
| `s_edge_f` | fall_edges writes fighter positions and air velocity | **writes guest fighter state during playback**: must be off |
| `s_rumble_t` | rumble via 0xBB440 | rumbles in replay: must be off |
| `s_trans_id`, `s_fall_no`, `s_area` | transition | `s_area` restored by d2s_after_floor (ok); full stage reset (bad, 5.2) |
| `s_fl[405]` / snow, `s_spray*`, `s_puff` | flakes, spray, breath | transient; leftovers; DOA2U replays flakes from the record (cosmetic) |
| d2s_deform `s_d` (Pt disp/speed/flags, orig y) | snow deformation | presses again from replayed bones on top of the end state |
| `s_fade[39]`, `s_cyl[4]` | occluder fades | recomputed per frame (ok) |
| `s_mir` | mirror | per frame (ok) |

Also: the comment at kokuan.c:1185 ("DOA3 re-runs the fight instead") is
wrong; DOA3 replays recorded frames.

**yozakura.c**:

| Static | What | In replay |
|---|---|---|
| `s_bl`, `s_bl_state`, `s_bl_tree`, `s_bl_alpha` | blossom shower, triggered by `yoz_prop_impact` (guest 0xE8FD0, fight only) | end state; never re-triggers |
| `s_sim*`, `s_sim_count` | river ripple sim | continues from the end state (cosmetic) |
| `s_gp`, `s_bh`, `s_bh_at` | kicked petals, bone history | leftovers; re-kicked by replayed bones (acceptable) |
| `s_pet`, `s_float`, `s_wind` | falling / floating petals | ambient (ok) |
| `s_fade[31]`, `s_group*`, `s_prop_alpha`, `s_inst2_shown`, `s_river*` | fades / visibility | recomputed, but `cutscene_phase()` should be 0 in replay (4.3) |

Reset happens only on an xpr change; no per-round reset is used.

### 5.4 Plan (hook points)

1. **Snapshot ring** in d2s.c, indexed like DOA3's records:
   `idx = (MEM32(0x5CD560) - buffer_base) / 0x250` (up to 0x6EB x 8 fights =
   ~2400 slots per fight buffer set; skip the 0x5CD300 scratch record).
   Each stage module registers `save(void *dst)` / `load(const void *src)`
   and a size (Koku An: panel bits, debris, prop state, deform event list;
   Yozakura: shower state).
   - Post-hook on **ReplayRecordFrame 0x99F10**: save.
   - Post-hook on **ReplayPlayFrame 0x99D00** (and after 0x9A250): load from
     the index of 0x5CD558.
   - **ReplayBegin 0x9A060**: save the live end state aside; on leaving phase
     3 (ReplayEndFighter 0x9A130, or a wrapper on 0x98F40 that sees the
     phase change) restore it, so the next round continues correctly.
   - On the seek flags 0x5CD550 / 0x5CD235: clear transient particles
     (spray, breath, kicked petals).
2. `d2s_after_floor()`: do not set `s_reset` / `s_se_reset` when phase
   0x596A37 == 3; keep the `s_area` update.
3. Pass replay state to the stage: `k_g[s].draw(live)` gets a mode
   (fight / replay / reel) or the modules call `d2s_replay()`.
4. Koku An in replay: no break detection in panels_frame, no fall_edges
   writes, no rumble; panel breaks come from the snapshot, and the break SE
   is played when the restored panel bits change (not via rumble).
5. Deformation: either snapshot the Pt arrays per frame (large) or log press
   events with the record index and rebuild from orig y on seek (preferred).
6. Highlight reel 0x83A20 / Story demo 0x83600 replay older fights from
   0x99CC0 slices: the snapshot ring must be per fight buffer (8 slots), or
   these reels accept the end state.

---

## 6. Stage id capacity and tier pairs

### 6.1 File tables and ids

- **LoadStageFiles 0x86120** (AL id, BL slot): id < 0x32 uses the low table
  0x3026E0 (all rows TST: 0x39B / 0x39A / 0x39D); otherwise
  **g_awStageFileIDsHigh 0x3027F8** + (id - 0x32) * 6, rows 0x32..0x5D. Rows
  0x4E-0x5D are dmy.bin placeholders (0x47A...); row 0x5E is partial
  {0x495, 0x494, 0} and another table starts at 0x302906. So **ids > 0x5D
  need the table relocated** (literal 0x3027F8 in 0x86120 and in the preload
  0x840D0) - guide section 5.
- Signed-char hazards for ids >= 0x80: the tier table below is indexed by
  `(char)id`; signed compares at 0x76367, 0x7A7B5, 0x7ACA3, 0x7C505, 0x7C544.
  **Keep imported ids in 0x4E..0x7F (50 ids).**
- **g_aStageStartPositions 0x3038F0** + id*8 {count, ptr}: rows 0x32..0x4D,
  default 0x303B60 for others. Readers 0x762B0, 0x7A370, 0x7A636, 0x7C500,
  PlaceFightersAtStageStart 0x7C540. Imported stages get the default start
  positions (fine unless a stage needs its own).
- Switch jump tables on the stage id all default safely: 0xDBA40, 0xDBCC0,
  0xE8DC0, 0xE8E60, 0xE8FD0, 0xE90B0, 0xE9160, 0xE92C0, 0xA7990, 0xA8B10,
  0xAB240, 0xABA50, 0xB2C10, 0xB37C0, 0xE5740, 0xDEF60, 0xA68C0, 0xA0710,
  0x93210, 0x17B030, 0x51150.
- g_awLoadedStageBySlot 0x299D48 is u16 (no limit).
- No stage bitmask, unlock or save field indexed by stage id was found
  (unverified for the save file).

### 6.2 Blocker: the tier-partner table is read out of range

**g_abStageTierPartner 0x2FF818** is indexed by `(char)id`, 0x4E bytes long
(DOA2U's layout plus DOA3's pairs: upper 0x34/0x35/0x36/0x3F/0x49 with lower
0x42/0x3C/0x40/0x43/0x4D; lower ids hold 0xFE, others 0xFF). For 0x57 the
lookup reads 0x2FF86F = CharacterToStoryModeID[7] = 0x07; for 0x58 it reads
0x08. DOA3 therefore treats **both imported stages as upper tiers whose
partner is stage 7 / 8**: **AssignStageToSlots 0x7CBA0** queues that partner
into the other stage slot and LoadStageFiles loads the low-table row (stgTST
xpr / sTST_dat.bin, 0x39A / 0x39D) into it, wasting a slot and a load; and
**PreloadNextFightStage 0x7BD50** skips preloading the next fight's stage
after an imported stage (0x7BE23 / 0x7BE68).

Readers: WaitForTierPartnerLoad 0x7D4F0 (from ApplyStageTierSwitch 0xA8562),
IsTierPartnerLoaded 0x7D660, 0x7CAC0, 0x7CBA0, 0x7CC80, 0x7B700, 0x7B960,
0x7BD50, ResetTierForRound 0x76DD0 (loop bound 0x4D at 0x76E1B), 0x1898D0,
0xA8D38, StoryModeInit (0x77022, 0x77031; bound 0x4E at 0x77039). Slot
records 0x5B20F6 + slot*3 {pending, pending id, loaded id}; slot lookup
FindStageSlot 0x7C1A0.

**Fix**: relocate the table to a host-filled 0x100-byte guest block
(`g_stage_tier`): copy DOA3's 0x4E bytes, 0xFF for 0x4E..0xFF, then pair
entries for imported upper/lower stages; rollback-tagged edits at every
reader above (literal 0x2FF818) and raise the bounds at 0x76E1B / 0x77039.
Add it to the guide section 9 table list.

### 6.3 Tier pairs that use two stage slots

DOA3's slot machinery already supports an upper/lower pair: AssignStageToSlots
0x7CBA0, slot records 0x5B20F6, StageBank 0x59D084, StageBankIndex
0xC59865, ResetTierForRound 0x76DD0 / 0x1898D0 (restore the upper slot at
round start), ApplyStageTierSwitch 0xA8510 with WaitForTierPartnerLoad
0x7D4F0, and the replay record (+0 slot, restored by 0x9A250). An imported
pair needs: its own id per tier, a file row per id (6.1), the pair entries in
the relocated partner table (6.2), per-stage hooks at 0xA8510 (as Koku An's
`nk_tier_switch`, rollback.480, already does for its single-slot fall), and
both dats within the 0x48000 preload limit.

### 6.4 Verdict

Ids 0x4E..0x7F are usable (50 ids), with three relocations: the file-id table
for ids > 0x5D, the tier-partner table (needed **now**, even for 0x57/0x58),
and the Stage Select variant array for a third singles stage. Avoid ids >=
0x80.

---

## 7. Ordered implementation plan

1. Tier-partner table relocation (6.2): removes the TST load and restores
   next-stage preload for 0x57 / 0x58. Small, high value.
2. `d2s_reel` / `d2s_replay` / `d2s_live_fight` helpers; Yozakura
   `cutscene_phase()`; Koku An reel gating and set 3 (4.3).
3. `d2s_after_floor` replay guard (5.2) and Koku An replay gating of
   fall_edges / rumble / break detection.
4. Stage Select: category field, hook move to loc_000D84BD, variant array fix
   (1.4).
5. Pools: `d2s_pool_build`, Story / TA pool relocation, Tag-mode refill hooks,
   GetNextFightStage override, attract (3.3).
6. Replay snapshot ring with per-stage save/load (5.4); Koku An panels, prop,
   debris, deformation events; Yozakura shower.
7. File-id table relocation when a stage needs an id > 0x5D (6.1).

Effort: 1-3 about a day; 4-5 two days; 6 two to three days including tests
(replay seek, highlight reels, Tag modes).

## 8. Shared-function notes for the coordinator

- ApplyStageTierSwitch 0xA8510 (plate already describes rollback.480):
  calls WaitForTierPartnerLoad 0x7D4F0, which reads the partner table; it
  must use the relocated table too.
- ApplyStageModeReverbRoom 0x1046A0 reads replay record +6 (camera mode);
  imported stages' reverb in replays depends on it.
- 0x104090 shows how DOA3 stages store state in replay records (+0x50..+0x68,
  phases 0-2; read back in phase 3 from 0x5CD558). Free record space beyond
  +0x68 is unverified; a host snapshot ring avoids depending on it.
- SetupFloorAndWalls is re-run by 0x9A250 during replays: every host hook on
  it (d2s_after_floor) must be replay-aware.
- The kokuan.c:1185 comment about replays should be corrected when that file
  is next edited.

## 9. Open questions

- Whether DOA2U offers Yozakura / Koku An as Tag stages (see the per-stage
  port docs); this decides 1.3 / 2.2 / Tag pools.
- The exact scene value during the attract flyby reel vs Stage Select (both
  read as 2 statically; confirm at run time with Logging=1).
- Where the 16-byte variant array is cleared (not located; assumed on Stage
  Select entry).
- Whether highlight reels (0x83A20) should show imported stages' fight-time
  state (needs the per-fight snapshot set) or accept the end state.

## 10. Ghidra (Default.xbe) names written by this research

Named, with plate comments (all were unnamed `FUN_` before):
BuildStageSelectListFromRange 0xCD620, PickRandomStageListIndex 0xD4310,
ConfirmStageSelectAndStartBattle 0xD5570, GetNextFightStage 0x77DC0,
PickRandomIndexNoRepeat 0x7E0F0, FillStageListFromPool 0x7E290,
BuildRandomStageList 0x7E430, BuildRandomOpponentList 0x7E360,
SetupTimeAttackSingleFights 0x772C0, SetupTimeAttackTagFights 0x776D0,
SetupTagBattleFights 0x77390, SetupSurvivalFights 0x77A70,
SetupSparringWatchFight 0x77C10, SetupVersusRandomCharacters 0x77870,
NextAttractDemoStage 0x530E0, AssignStageToSlots 0x7CBA0, FindStageSlot
0x7C1A0, IsTierPartnerLoaded 0x7D660, WaitForTierPartnerLoad 0x7D4F0,
PreloadNextFightStage 0x7BD50, ResetTierForRound 0x76DD0, ReplayFrameTick
0x98F40, ReplayRecordFrame 0x99F10, ReplayPlayFrame 0x99D00, ReplayBegin
0x9A060, ReplayEndFighter 0x9A130, ReplayApplyStageState 0x9A250,
AllocateReplayBuffers 0x99C20, GetFightReplayBuffer 0x99CC0,
PlaceFightersAtStageStart 0x7C540.

Data tables were not labelled (described here only): 0x2FF818 tier partner,
0x303488 Story / TA pool, 0x3034B8 Tag pool, 0x3034D0 two-human cycle,
0x30E3A8 attract, 0x30E3B8 / 0x30E3C8 CPU-vs-CPU, 0x3038F0 start positions,
0x29CA54 list ranges, 0x9B76C4 select order.
