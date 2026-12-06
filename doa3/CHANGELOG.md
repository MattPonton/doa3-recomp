# DOA3 3.1 changelog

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
