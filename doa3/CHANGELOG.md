# DEAD OR ALIVE 3 changelog

## 3.0.0 — Unreleased

- **DEAD OR ALIVE 3 (EUROPE)**: added native support for the EUROPE release
  alongside JAPAN and DEAD OR ALIVE 3++ inside the same executable. Install it
  from a disc image in the GAME menu; shared disc files are reused automatically
  so only the version-specific files are copied, and each version keeps its own
  save (with optional **Sync saves across versions**).
- **DEAD OR ALIVE 2 ULTIMATE stages**: import stages directly from a DEAD OR
  ALIVE 2 ULTIMATE disc image under **Additional Content** in the GAME menu,
  including their music, announcer voice lines, stage effects, mirrors,
  deformable snow/sand, tier transitions, and an optional **Bloom effect**
  toggle.
- **GAME menu redesign**: unified **Game version** selector (`JAPAN`, `EUROPE`,
  `DEAD OR ALIVE 3++`) with contextual install, restart, and remove actions,
  plus a dedicated **Additional Content** section for DEAD OR ALIVE 3++
  costumes, DEAD OR ALIVE 2 ULTIMATE costumes, and DEAD OR ALIVE 2 ULTIMATE
  stages (separating costume and stage files so either can be added or removed
  independently).
- **Storage layout**: version-specific files and additional content now live
  under `HDD\D\` (migrated automatically on launch; existing saves and settings
  are untouched).
- **Update notifications**: newer release alerts now appear as a top-center
  toast notification with a chime instead of the old banner.
- **GAME DIP SWITCHES**: Upon creating new DIP switches that would affect game
  balance, the **DIP SWITCHES** section now has two sub-sections: *Quality of Life*
  and *Game Balance*.
- New Game Balance DIP Switch: **Fix Inverted Tag Attacks**. When enabled, this
  fixes a bug in Tag mode when two players control a single team. The inactive
  player of the team would perform the inverse direction of their Tag Attack if
  the active player was back-turned at moment of input. For example, if the
  inactive player pressed 4F+P+K while the active player was back-turned, then
  the inactive player would tag in with the 6F+P+K attack.
- New Game Balance DIP Switch: **Fix Guarding after a buffered Back Dash**.
  When enabled, this fixes a bug when holding Back (4_) after inputting a
  buffered Back Dash. The player would go into the Guarding Walk animation
  instead of Backwards Free Step after the Back Dash move completed.

## 2.1.2 — 2026-12-15

- Linux and Steam Deck: fixed players being dropped from online rooms, or
  failing to join them, while the connection was fine.
- Linux and Steam Deck: fixed menu buttons sometimes registering twice, such
  as the Quit prompt flashing and jumping back to No.
- Linux and Steam Deck: keyboard keys can now be rebound in the Esc menu.

## 2.1.1 — 2026-12-15

- Online play now works between Windows and Linux (Steam Deck): players on
  the same release see each other's rooms and can play each other.
- Linux: watching a finished online match no longer stops with "could not
  open the UDP port again after the restart".
- Known issue: joining a room can take several tries, or fail, on some
  connections (for example a strict NAT or Wi-Fi). This will be improved in
  a later update.

## 2.1.0 — 2026-12-15

- **Linux and Steam Deck**: each release now also comes as a native Linux build
  (`DOA3-vX.Y.Z-linux-x64.tar.gz`) for 64-bit Linux with glibc 2.38 or newer
  (SteamOS included) and a Vulkan graphics driver.
- **Automatic updates**: when a newer release is announced, **Download and
  install** in Esc > Game downloads it in the background and checks it before
  anything is installed (against GitHub's checksum, and on Windows its digital
  signature). **Restart and update** installs it at once; otherwise it installs
  when you quit the game. Only the game itself is replaced: your settings,
  saves and game files are left as they are.
- `DOA3.exe` is now digitally signed, so Windows SmartScreen and antivirus
  programs should warn about it less.
- Improved online netplay performance during fights, especially on lower-end
  PCs, reducing frame drops during rollbacks.
- **Notifications** switch on the Online screen (on by default): while you
  play offline, a notice at the bottom right (with the coin sound) tells you
  when someone creates a public room you can join.
- New notifications, shown while the menu is closed. While you host a room,
  a notice at the bottom of the screen tells you when a player joins, gets
  ready (with the Survival coin sound) or leaves. A player you kick is told
  they were kicked. Screenshot notices now use the same style.
- Online messages (waiting for a player, a match or replay ending, out of
  sync) now appear as notifications at the bottom of the screen instead of
  a box at the top. Errors when joining a room, or when the host
  closes it, also show over the menu.
- Online play, spectating and replays now use the Music, Sound Effects and Voice
  volumes from your own offline save, except as a player in Free Play rooms.
- Added **Output device** in the Sound menu: choose the speakers or headphones
  the game plays through, or Windows' default device. On the default device,
  the game now follows Windows when you change your default speakers or
  headphones while it runs (it used to keep playing through the old ones).
- The online menu's info bar button is now a circled **i** at the far left, lit
  while the bar is showing.
- Online matches, spectating and replays: a speaker button in the Escape menu
  shows **Master volume** and **Output device**, so you can change them without
  leaving. Changes are saved, the same as in the Sound menu.
- Joining a room now checks that your game files match the host's before
  the game restarts, instead of failing after the restart.
- Spectators now see player names over Character Select and in-fight life bars
  (and in replays saved while spectating).
- **Create room** now has a **Game version** row (JAPAN or DEAD OR ALIVE 3++)
  when DEAD OR ALIVE 3++ is installed. It defaults on the version you're playing
  and can't be changed later in the room's options.
- The **Copy** button for a room's code is now to the left of the code.
- The room list now shows up to 6 rooms at a time (was 5). With more than 6, a
  scroll bar appears beside the list, and the mouse wheel scrolls it.
- Online: choosing **Create room** or **Enter code**, or joining a room from the
  list, without a player name now opens the name screen first, with a note saying
  why. Once you save a name, it carries on to the feature you chose.
- Fixed **Esc** on the **Enter code** screen (typing a room code) going back to
  the main menu instead of the Online screen.
- Player names over the life bars in online fights, spectating and replays
  are less transparent and easier to read.
- Spectator and Replay screens and info bars no longer show live-connection
  metrics (sync status, ping, input delay, rollback count).
- **Overscan** in the Display menu (off by default): zooms the game picture
  by 0.5% to 5% to simulate a CRT's overscan, hiding the edge gaps the
  original game left for it. Recompilation Menus and overlays are not zoomed.
- Removed the **Fix offset of menu layout** Dip Switch. Moving the menus by one
  pixel caused graphical problems in some places. To hide the one-pixel gap at the
  top and left edges, use the new **Overscan** setting in the Display menu instead,
  which zooms the picture slightly as a CRT's overscan did.
- Fixed the game running at the NVIDIA Control Panel's
  **Background Application Max Frame Rate** (for example 20 FPS) while it was
  the active window.
- OBS's **Game Capture** and other tools that hook the game now capture it
  directly, and keep capturing when the game restarts for an online match, a
  replay or a version change. You no longer need Window or Display Capture.
- Fixed gamepad navigation in online rooms so the Kick buttons on player cards
  can be reached with the D-pad / stick.
- Added **Sync saves across versions** in the Game menu (off by default): at
  boot, copies and re-signs the most recently modified save file from another
  installed game version into the version being launched.
- DEAD OR ALIVE 3++ can now be installed, and its costumes imported, from the
  mod team's release archive (`DOA3++v1_49.rar`) as well as from its disc
  image. Choosing an older or newer release states the version when denied.
- **Create a trace file** is no longer in the Game menu's Logging section:
  graphics now match the original Xbox, so bug reports no longer need it.
- Sparring: **Show Skill Info** is a new display pane (Off by default), replacing
  **Show Move Info**, that will show detailed information about the fighters and
  their current skill for either the **Left** (Player 1 by default) or the
  **Right** (Player 2 by default) side. Details include the fighter's standing
  and facing status, the current move's frame data, frame advantage, total frame
  count, hit level, and hit type. Additionally, shares the full frame data for
  the current attack String, and the opponent's current critical threshold
  damage. If the option is set to display, it automatically restores itself
  upon re-entering Sparring mode. Can also be toggled in online CO-OP Sparring,
  where it only shows on your own screen: turning it on does not turn it on for
  the other player.
- Sparring: **Show Frame Meter** is a new pane that displays below the existing
  Sparring HUD data. The pane is filled with the last 160 frames in the form of
  tall rectangles which are populated in various colors depending on the state
  of the most recent attacks performed. Each run of four or more frames of one
  color shows its frame count at its end, and a line under the meter gives the
  last attack's startup, total frames and advantage. Like Skill Info, it can
  also be toggled in online CO-OP Sparring, for your own screen only. There are
  ten colored states tracked for this release:
    (1) Green: Startup frames of an attack.
    (2) Red: Active frames of an attack.
    (3) Blue: Recovery frames of an attack.
    (4) Pink: Animation frames of a triggered throw or hold.
    (5) Light Pink: The frames when a fighter can break a throw or hold.
    (6) Amber: Frames when a fighter can't perform a defensive hold.
    (7) Yellow: Frames where a fighter is in a hit stun.
    (8) Teal: Guarding frames.
    (9) Purple: Knockdown frames.
    (10) Light Purple: Frames when a fighter can begin performing a down attack.
- Fixed Story mode's matching outfits with added costumes. Some Story opponents
  wear a special outfit to match yours (for example, Hayate in his third costume
  meets Hayabusa in his third costume). Picking a DOA2U, DEAD OR ALIVE 3++ or
  storage costume could trigger one by mistake. Now only the game's own costumes
  do. DOA2U's school uniform for Ayane counts as her third costume, the same as
  the game's.
- Fixed the **Staff Credits** setting in the game's Options always showing
  **On**, so it couldn't be turned off, while the **Unlock all characters,
  costumes and Theater movies** Dip Switch was on. The setting now comes from
  your save, as the switch's description says.

## 2.0.0 — 2026-12-05

- Implemented new menu system.
- Reverse engineered audio to be 1:1 accurate to the original Xbox.
- Implemented netplay with up to 4 players with spectator and replay support.
- DEAD OR ALIVE 2 ULTIMATE costumes can be imported from a DOA2U backed-up disc image file.
- DEAD OR ALIVE 3++ can be installed from its disc image and chosen under
  Game > Game version; each version keeps its own save.
- DEAD OR ALIVE 3++ costumes can be imported (from its disc image or its
  costumes.afs) and are available on both game versions, after any
  DEAD OR ALIVE 2 ULTIMATE costumes.
- Launch option `--version=<version>` starts a game version for that run only,
  whatever **Game version** is set to: `japan` (or `3.1`) for DEAD OR ALIVE 3
  (JAPAN), `plus` (or `3++`) for DEAD OR ALIVE 3++. The **Game version** row is
  locked while it is in use.
- **Pause while this menu is open**, on the Game screen (off by default).
- **Reflection resolution** on the Display screen: 1x (the Xbox's own
  size, default), 2x, 4x or 8x sharper stage reflections such as Ice
  Cave's. Reflections drawn at the screen's size, such as Azuchi's, follow
  Internal resolution.
- **Movie range** on the Display screen: Limited (default) shows the
  movies as the Xbox does; Full gives deeper blacks and brighter whites.
- The aspect ratio no longer changes how the game plays. A raw tag sent the
  tagged-out fighter farther on wider screens (it runs to the edge of the
  screen); it now travels the 16:9 distance at every aspect ratio.
- New dip switch "Skip to Press Start screen at boot": NOW LOADING shows
  briefly in place of the legal text, and the TECMO logo, the Team NINJA
  movie and the first opening movie (silently) are skipped, so the game
  reaches PRESS START in moments.
- Internal resolution support has been increased to add 5x (2400p).
- Sparring: Stagger Escape is one row per fighter, from 0% to 100%, and Show Move Info turns off when you leave Sparring.
- The Esc menu always takes the controllers while it is open (the "Capture
  gameplay input" option is gone), and every player's controller can move
  through it, not only Player 1's.
- PlayStation and other DirectInput controllers keep their player
  assignments after a restart.
- Random costumes: Randomly selected costumes that are currently marked as hairstyle only differences won't be selected if another fighter has the same costume.
- At 21:9 and 32:9 the legal notice at boot stays in the centered 16:9
  area like the TECMO logo, instead of being stretched across the screen.
- Game menus: the full line width and corners have been improved for all internal resolutions.
- Screenshots work at every internal resolution and aspect ratio (5x at
  32:9 failed before).
- Controls: binding a key that also moves through the menu (such as the
  arrow keys) no longer makes the list scroll on its own afterwards.
- Movies decode on a thread of their own instead of in the game's frame, so
  they no longer slow down or stutter on slower PCs. They show the same
  pictures at the same times as before.
- Free camera: Azuchi's reflections follow the free camera.
- Free camera roll: LB / RB tilt the camera, both together level it, and
  the sticks follow the rolled view.
- A player who plays on the keyboard can move through the Escape menu with
  their own keys: the keys they set for the D-pad (or left stick), A, B and
  the other buttons work like those buttons on a controller. Their keys
  take the place of the menu's own meaning of those keys (if the Enter key 
  is set as B button then it goes back); keys they did not set work as before, 
  and Escape always opens and closes the menu. Keys set to buttons the menu 
  has no use for (the right stick, Start) keep their usual menu meaning, so 
  the arrow keys and Enter still work with the default keyboard layout.
- The mouse cursor hides after a second without movement.
- The controller shortcuts (L3 + R3, L3 + R1, L3 + Y) no longer reach the
  game: they no longer skip the attract demo or throw an attack. While L3 is
  held, the game does not see L3, R3, R1 or Y on that controller.
- The menu's Sound screen shows its levels as bars that change by 1% (the
  game's music, effects and voice, as in its own Options, and the master
  volume), and shows a change at once (it kept the old value until the menu
  closed).
- A rare black screen after a long session (the game kept running, with
  sound, behind a black picture) should no longer stay: the graphics
  translator now ignores the impossible settings that caused it.
- With the random costume dip switches on, a Time Attack opponent keeps its
  costume and colors when you continue after losing (CONTINUE?), as it
  would without them; Previously, it picked a new costume.
- Zack's costume 3 (the metallic suit) now reflects the stage when he joins
  Survival as a later opponent (with the random costume dip switches on).
- Fight life bars: smoother edges at 2x internal resolution and up, with
  no light gaps along the top of an empty bar.

## 1.0.3 — 2026-10-30

- Fixed movies on slower PCs (1.0.2): they started too fast and then
  flickered to black for the rest of the movie.

## 1.0.2 — 2026-10-29

- **Exit Game** button on the General tab.
- The mouse pointer over the game hides after a second without moving while
  the Esc menu is closed, and comes back when you move the mouse.
- A "Screenshot saved" notice appears in the corner after a screenshot (it is
  never in the picture).
- New **Logging** section at the bottom of the General tab: **Write log
  files**, and **Create a trace file** (moved out of the developer tools) for
  graphics bug reports.
- Controller defaults: White is now on LB and Black on RB, and White is listed
  above Black in the Controls table. A saved layout is kept; press **Reset to
  defaults** on a player's tab to get the new one.
- Master volume starts at 80% on a first launch (100% was loud). A saved
  volume is kept.
- The empty `HDD\Z` folder is no longer created. It can be deleted.
- Fixed Omega's KO on slower PCs: it could slow to a crawl, show a blue
  screen, lose both fighters or restart the KO, and leave the title screen
  and later fights drawn wrong until the game was restarted. The KO is also
  much lighter on every PC now, and plays in the original's slow motion
  (20 frames per second, as on the Xbox).
- Fixed a CPU tag team getting the same character in the same costume as
  your tag partner when **Random includes alternate costume colors** (or
  storage costumes) is on, in Time Attack and Survival.
- Settings now save in a folder whose path has characters outside your
  Windows language (for example a Japanese or accented user name), where
  **Save** used to fail.
- If Windows won't let the game write to its folder (Program Files, a synced
  OneDrive folder, Controlled folder access or an antivirus), a warning now
  says so at launch and on the General tab, instead of **Save** silently
  doing nothing.
- Keyboard **Reset to defaults** now also binds the sticks: T / G / F / H for
  the left stick (up, down, left, right) and the arrow keys for the right.
- **Unlock all characters, costumes and Theater movies** is now a dip switch
  on the General tab. Your save is not changed.
- Controller shortcuts: L3 + R3 opens or closes the Esc menu, LB / RB change
  tabs while it is open, L3 + RB takes a screenshot, and L3 + Y shows or hides
  the performance overlay.
- DirectInput controllers (arcade sticks, fight pads and other non-Xbox
  controllers) now work and can be assigned and rebound on the Controls tab.
- Movies (the intro, endings, credits and the Theater) take much less CPU to
  decode, and their frames are shown at even intervals (many came a little
  late, then early), so they play more smoothly, especially on slower PCs.

## 1.0.1 — 2026-10-27

- Fixed the game not booting for some players in borderless mode (it hung on
  a black screen; windowed mode worked). Audio setup could read memory that
  belonged to another part of the program, depending on the display size.

## 1.0.0 — 2026-10-27

First release of the Dead or Alive 3 (JAPAN, 3.1) recompilation. Since 0.0.128:

**Game**
- Dip Switches (General tab), all off by default so the game plays as on
  hardware: left stick in menus; Random as the default stage option (Tag and
  Team Battle included); Random picking alternate and storage costumes;
  shared costumes with a different option; corrected menu pixel offset; the
  KO replay and the winner pose only after a match's final round; Beach's
  and Aqua Palace's places on the Stage Select world map; and a fix for
  Lorelei's double-hit ledge falls (a throw's damage lost on the fall's
  first hit, or the landing damage dealt twice).
- Storage costumes (TDATA): up to 99 per character, with x / y / l options;
  the costume list scrolls past nine.
- Options > Video > Regulator (gamma, brightness, contrast) now changes the
  picture.

**Sparring**
- Record and play back the dummy's inputs (three slots, loop); playback
  follows the dummy's facing, so forward stays forward after a side switch.
- A second controller can take the dummy, or in Tag Sparring your partner.
- Hold the Stagger Escape value for either fighter.
- Show Move Info (frame data).

**Graphics**
- Menu and HUD line work matched to hardware at 16:9, 21:9 and 32:9: line
  widths and positions, box corners, panel edges, the supersampled menus'
  half-pixel offset and averaging, and atlas sprites no longer bleeding into
  their neighbors (character names, Options buttons).

**Escape menu and app**
- Tabs reorganized: General first (check for updates at boot, logging, dip
  switches); Video (menu size, performance overlay); Photo Mode (free camera,
  hide either fighter or the HUD, screenshots); Sparring; developer tools
  moved out of view.
- Check for updates at boot (announces a newer GitHub release; never
  downloads anything).
- Keyboard layout on Reset to defaults when the input device is Keyboard.
- First-run setup starts the game in a fresh process after copying the disc
  image (it could close instead of starting).
- The executable carries a plain placeholder icon; the window uses the
  title image from the user's own disc.

**Known issue**
- Audio is not yet 1:1 with hardware; work on it continues.

## 0.0.128 — 2026-10-13

- Extend the centered ultrawide character-select portrait and backing-panel
  correction to 2×1/four-slot layouts, including Tag Battle. Preserve the
  existing solo layout, 4:3/16:9 behavior and main-menu pixel offsets.
- Cache generated shader bytecode between launches with validated cache
  records and normal compilation fallback for missing or damaged entries.
- Reduce audio voice-retirement waits using IRQ wakeups and control-only
  idle notifications, preserving guest acknowledgement and deterministic
  audio behavior.
- Remove redundant shader constant uploads and unused CPU vertex-operand
  fetches. Expand texture-cache capacity within the existing byte budget,
  reuse compatible allocations, batch initial mip uploads, consolidate
  staging allocations and avoid redundant texture decode copies.
- Add opt-in frame-phase, texture, shader and audio timing diagnostics and
  regression tests. Retain native 60 Hz logic and low-latency frame pacing.
- Preserve upstream v0.0.123–v0.0.127 settings, audio/streamer controls and
  diagnostic changes. The separate experimental Online carousel and
  120/240 Hz work are not part of this update.
- **Known issue:** Hayabusa Story intro startup spikes remain around
  31–38 ms in live testing; separate presentation stalls also remain.
  Component benchmark gains do not establish an overall hitch fix.
- Validation: Release builds as v0.0.128, and all 12 selected regression
  suites pass after integration with the latest 3.1 changes.

## 0.0.122 — 2026-10-13

- Align character-select previews and their dark backing panels with the
  centered 16:9 interface at 21:9 and 32:9. Move portrait viewport centres
  and clipping together while preserving the models' projected proportions
  in both CPU and GPU rendering paths.
- Preserve 4:3/16:9 behavior, ordinary world rendering, offscreen targets,
  full-screen fades, and the existing main-menu pixel offsets.
- Extend HUD layout regressions for both portrait sides, model width, panel
  alignment, and target isolation. All four aspect/HUD/timer tests and the
  Release build pass; the user confirmed both ultrawide ratios look correct.

## 0.0.121 — 2026-10-13

- Replace the player selector in Controls with Player 1–4 tabs. Keep Player 1's
  Automatic device default; default Players 2–4 to None. Existing saved device
  assignments, bindings, and Xbox controller types remain supported.
- Add **Capture gameplay input in Escape menu**, enabled by default. While
  settings are open, all four players send neutral gameplay input while raw
  controller input remains available for menu navigation and rebinding. Turn
  the option off for controller passthrough; Controls > Save persists it.
- Add independent **Hide Player 1** and **Hide Player 2** options under Debug >
  Screenshots and UI. Hide fighter model draws, including their model shadows
  and reflections, without altering simulation or collision diagnostics.
  Visibility resets on launch or Debug reset and is unavailable online.
- Preserve native Start-pause hitbox/hurtbox rendering, confirmed working by
  the user. Keep the existing main-menu pixel offsets and native 60 Hz build.
- Input routing/rumble, native PS4 support, visibility filtering/settings, and
  combat overlay regressions pass (seven tests).

## 0.0.78 — 2026-10-12

- Center the HUD in a 16:9 area for 21:9 and 32:9, including its clipping
  rectangles. Retain full-width scaling in both 4:3 modes and 16:9, and
  preserve native menu pixel offsets. World geometry, collision overlays,
  offscreen rendering and full-screen fades keep the full render area.
- Keep collision overlays visible during native pause in the same fight,
  including when first enabled while paused. Do not advance attack timing
  while reading frozen geometry. Invalidate snapshots on stage, mode or
  fighter changes; unpaused stale snapshots still expire normally.
- Aspect/HUD layout, combat geometry/paused snapshots, and timer/HUD fade
  regressions pass (six tests), and the Release build succeeds. The new
  ultrawide HUD and paused collision behavior still need in-game confirmation.
- Correct the persistent horizontal seam between the timer frame's upper
  rim and lower body. Clamp the body's top half-texel strip to its first
  artwork row, preventing bilinear filtering from sampling transparent
  atlas padding. Apply the same correction to its shadow without moving
  the frame, stretching the remaining artwork, or changing other textures.
- Add timer-edge regressions for 1x–4x scaling, all five aspect widths,
  shadow fading, unchanged interior UVs, and unrelated geometry. These and
  the existing HUD fade test pass. The timer seam fix is confirmed in-game
  at 3x resolution.

## 0.0.77 — 2026-10-12

Adds five aspect-ratio choices and the input-focus toggle, and includes the
castle-fire, Omega entrance, timer-shadow and Ice Cave rendering corrections
delivered since 0.0.76. Release builds and the aspect-ratio and input regression
tests pass. The new ultrawide modes still need in-game visual confirmation.

These fixes retain native 60 Hz rendering and gameplay. Experimental 120/240 Hz
presentation remains on its separate branch. The Release build and six suites
(clipping, HUD fade, point sprites, frame history, reflection mask and combiner
cache) pass on this native-rate version.

### Input focus setting

- Add **Input only when focused** to Escape > Controls. Enabled by default;
  disable it to allow background gameplay input. The setting applies to
  keyboard, Xbox and PS4 controllers across all four players and is persisted
  by Controls > Save in `doa3_input.ini`.
- Keep controllers connected while filtering unfocused input to neutral.
  Report focus-driven releases/restores as changed input packets even when
  the physical controller's packet has not changed. Cancel pending rebinding
  when focus is lost; existing menu, free-camera and rumble focus rules remain.
- Extend input regressions for focus transitions, background input, live
  setting changes, keyboard/PS4 routing, persistence and older settings files.

### Aspect ratios

- Expand Video > Aspect ratio to 4:3 (Full Screen), 4:3 (Anamorphic), 16:9,
  21:9 and 32:9. Full Screen uses a 3/4 projection ratio; Anamorphic and 16:9
  use 9/16; ultrawide modes use 9/21 and 9/32. Both 4:3 modes use the same
  4:3 display area.
- Update the mapped 3.1 projection float and cached video flags at startup
  and frame boundaries, including switches between the two 4:3 modes without
  resizing. Fit presentation and combat overlays to each display ratio.
- Save the selection under Video/AspectRatio and migrate legacy Widescreen=0
  to 4:3 (Anamorphic). Leave the original XBE on disk unchanged.
- Add regression coverage for all five modes, exact projection bits, 1x/2x/3x
  target sizes, cached flags, persistence and legacy settings migration.

### Ice Cave reflection triangles

- Fix precision loss when clipping large reflection vertices against the near
  plane. Some intersections collapsed to the screen origin, producing dark
  translucent triangles across Ice Cave during movement even at native 60 Hz.
- Calculate independent endpoint weights in double precision and pin each
  intersection to its clip plane, preserving colors and both texture UV sets.
  The correction applies to the shared clipper rather than specific meshes.
- Add 12 captured-triangle regression fixtures, checking both winding orders,
  projection, ordinary attribute interpolation and eye/near-plane clipping.
  Clipping and reflection-mask tests pass; the user confirmed the corrected
  Ice Cave appearance in game.

### Round-start timer shadow

- Preserve transparent black vertex colors in the HUD's texture-times-diffuse
  program. The timer shadow previously appeared fully opaque before the timer
  faded in because zero color was mistaken for a missing diffuse attribute.
- Add a regression for the captured shadow fade and isolation of the existing
  fallback for other rendering programs.

### Omega entrance blur

- Retain the completed guest frame for framebuffer-sampling effects. The
  previous pre-overlay capture replaced history during rendering and removed
  accumulated after-images, weakening Omega's Story entrance blur.
- Preserve the game's blend strength and UV offsets; no global blur multiplier
  is added. Native HUD/text can appear in trails where the game requests it,
  as seen in the supplied original-game footage. Host overlays remain
  outside the guest frame history.
- Extend the frame-history WARP test to check history stability during drawing,
  after-image persistence across multiple frames, and fresh captures after
  inactivity. In-game comparison of the corrected entrance remains pending.

### Castle fire particles

- Preserve the guest's particle colors and fading for T3-only point sprites.
  Ryu's burning-castle scene supplies orange embers with changing opacity;
  the legacy texture-only fallback discarded both and made them bright white.
- Use the captured NV2A register-combiner state for inline and array point
  sprites, with the generated sprite coordinates supplied to texture unit 3.
  Other texture programs and the older marker-based path retain their behavior.
- Add a WARP rendering regression test for the castle's shader, sprite alpha
  mask, particle tint/fade, texture-colored particles, and shader cleanup.
  Release compilation and the point-sprite and combiner-cache tests pass;
  the corrected cutscene still needs in-game visual confirmation.
