# Dead or Alive 3 — Static Recompilation for Windows and Linux

A native Windows and Linux (Steam Deck included) port of the original Xbox
**Dead or Alive 3**, made by
translating the game's executable into C and running it on a purpose-built
runtime (kernel, Direct3D 11 renderer, DirectSound on OpenAL Soft, input and
networking).
No emulator is involved.

This fork targets the **JAPAN release** (Redump's name for the disc; title ID
TC-001, XBE certificate region Japan), whose balance the competitive community
calls **v3.1**. The setup screen names the release of any other Dead or Alive 3
disc it is given (USA, EUROPE, KOREA). Version 1.0 is a faithful 1:1 port of
that version. Changes to how the game plays are optional **Dip Switches**, all
off by default; a few small changes are always on (see
[Changes to the game](#changes-to-the-game)).

**Status:** v2.1.0 — every game mode is playable, with menus and HUD matched
to hardware at 4:3, 16:9, 16:10, 21:9 and 32:9, and audio 1:1 with the Xbox.
Online play uses rollback netcode for up to four players, with spectating and
saved replays. DEAD OR ALIVE 2 ULTIMATE and DEAD OR ALIVE 3++ costumes can be
imported, and the DEAD OR ALIVE 3++ mod can be installed and played as its own
game version. It runs natively on Linux and the Steam Deck, and updates itself
from the menu. Work continues on performance for low-end PCs.

## Features

- Native x86-64 builds for Windows and Linux (Steam Deck included)
- Windowed or borderless fullscreen
- Aspect ratios: 4:3 (full screen or anamorphic), 16:9, 21:9 and 32:9
- Internal resolution 1x (480p), 2x (960p), 3x (1440p), 4x (1920p) or 5x
  (2400p), and sharper stage reflections (up to 8x)
- Online play with rollback netcode: rooms for up to four players (VS
  Singles, VS Tag, CO-OP Time Attack, CO-OP Survival, Sparring and Free Play),
  public or private with a PIN, joined through a room list or a room code;
  spectators are supported; matches saved as replays
- DEAD OR ALIVE 2 ULTIMATE costumes, imported from your own DOA2U disc image
- DEAD OR ALIVE 3++ (version 1.49 only): install the mod from its disc image
  or its release archive (`.rar`) and choose it as the game version; its
  costumes can be imported for both versions
- Keyboard, Xbox, PS4 (DualShock 4) and PS5 (DualSense, DualSense Edge)
  controllers, plus other DirectInput controllers such as arcade sticks and
  fight pads, up to four players, with per-player bindings and rumble (Xbox,
  and PlayStation over USB). On Linux, the controllers SDL3 supports, the
  Steam Deck's own controls included
- Master volume plus the game's own Music / Sound effects / Voice levels
- Streamer mode: mutes the licensed Aerosmith songs wherever they play
- Dip Switches: optional fixes and quality-of-life changes (Random on the
  stage select, Random picking alternate and storage costumes, shared
  costumes, left stick in menus, Stage Select world map locations, ledge
  fall damage on Lorelei, replay and winner pose only on a match's final
  round, skipping straight to PRESS START at boot)
- The game's own gamma, brightness and contrast settings (Options > Video >
  Regulator) work as on hardware
- Sparring: a Skill Info pane (frame data, advantage, hit level, status) and
  a Frame Meter, also in online CO-OP Sparring; record and replay the dummy's
  inputs, give the dummy (or, in Tag Sparring, your tag partner) to a second
  controller, and hold the Stagger Escape value
- Photo Mode: free camera (with roll), hide either fighter or the HUD, and
  screenshots (PNG) at render resolution, without the overlay
- Updates: a newer release is announced at boot, and can be downloaded and
  installed from the Game screen

## Getting started

1. Download the latest release from the **Releases** tab and extract it
   anywhere you can write to:
   - **Windows**: `DOA3-vX.Y.Z-win64.zip`, then run `DOA3.exe`.
   - **Linux**: `DOA3-vX.Y.Z-linux-x64.tar.gz`, then run `DOA3` from the
     extracted folder (keep the `lib` folder beside it). It needs 64-bit
     Linux with glibc 2.38 or newer and a Vulkan graphics driver.
   - **Steam Deck**: in Desktop Mode, open this repository's **Releases** page
     in a browser, download the Linux archive and extract it as above. To play
     from Gaming Mode, add `DOA3` to Steam as a non-Steam game.
2. On first launch, choose your own disc image of Dead or Alive 3 (Japanese
   release) in `.xiso` or `.iso` format. The game files are copied into
   `HDD\D` next to the game and save data is created; after that the game
   starts normally (the window closes and reopens once while it restarts).

Later releases can be downloaded and installed from the game's own menu
(**Game** > **Download and install**).

Game files are **not** included and are never downloaded. You need your own
legally obtained copy. The same goes for the optional imports under **Game**
in the Escape menu: DEAD OR ALIVE 2 ULTIMATE costumes come from your own DOA2U
disc image, and DEAD OR ALIVE 3++ from its own disc image or release archive.

Files the port keeps next to `DOA3.exe` (on Linux, next to `DOA3`, with `/`
in place of `\`):

| File / folder | Contents |
| --- | --- |
| `doa3_settings.ini` | Video, audio and general settings |
| `doa3_input.ini` | Controller and keyboard bindings |
| `HDD\D\` | The game files copied from your disc image |
| `HDD\D_2U\` | Imported DEAD OR ALIVE 2 ULTIMATE files: costume and stage archives, DOA2.xbe, music and voices |
| `HDD\D_3PP\` | DEAD OR ALIVE 3++ files and its imported `costumes.afs` |
| `HDD\E\TDATA\54430001\` | The game's save data and storage costumes (DEAD OR ALIVE 3++: `54430000`) |
| `HDD\NETPLAY\` | A separate save folder used during netplay, so online matches never touch your own save |
| `Replays\` | Saved netplay sessions |
| `Screenshots\` | Screenshots |
| `Snapshots\` | Game memory snapshots (developer tool); kept between launches |
| `doa3_log.txt` | Log, only when **Write log files** is on |
| `doa3_netplay_log.txt` | The log of a netplay session, replay or spectated match, only when **Write log files** is on (kept apart so a later offline run does not overwrite it) |
| `Diagnostics\` | Developer captures, only when diagnostics are on; cleared at each launch |
| `ShaderCache\` | Compiled shaders, kept so later launches start faster; safe to delete |
| `Update\` | A downloaded update waiting to be installed; removed once it is installed |

## Settings (Escape menu)

Press **Escape** (or **L3 + R3** on a controller) at any time to open the
menu: a list over the game with **Game**, **Online**, **Display**,
**Sound**, **Controls**, **Photo Mode**, **Sparring** and **Quit** (it asks first:
the row turns red and **Left / Right** picks No or Yes); Escape closes it. Use the arrow keys
or the d-pad to choose, **Left / Right** to change a setting, **Enter / A** to
select and **Escape / B** to go back; the mouse works too. The line under
the list explains the selected setting. Changes apply immediately and are
saved when you leave the screen; each screen has **Reset to defaults**.
The menu opens on the screen it was closed on (the main list instead, if
that screen no longer applies, such as Sparring after leaving Sparring);
hold **Escape** or **L3 + R3** for three seconds to jump to the main list.
While the menu is
closed, the mouse pointer hides after a second without moving and comes back
when you move the mouse.

### Game

- **Game version** (shown once DEAD OR ALIVE 3++ is installed): DEAD OR ALIVE
  3 (JAPAN) or DEAD OR ALIVE 3++. Each keeps its own save. Changing it offers
  to restart the game as that version right away.
- **Pause while this menu is open** (off by default): holds the game and its
  sound while the menu is open, movies included. Never during online play.
- **Sync saves across versions** (off by default; shown with **Game
  version**): at boot, if another installed game version has the most
  recently modified save, copies that whole save (unlocks, records and
  settings) over this version's and re-signs it. Takes effect at the next
  launch.
- **Check for updates at boot** (on by default): asks GitHub whether a newer
  release exists and shows a short notice over the game if so. **Check for
  updates now** checks again.
- **Download and install** (shown when there is a newer release) downloads it
  in the background (**Cancel the download** stops it) and checks it before
  anything is installed: against GitHub's checksum, and on Windows that it is
  signed by the same publisher as the game you are running. **Restart and
  update** then installs it at once; otherwise it installs when you quit the
  game. Only the game itself is replaced (on Linux, with its `lib` folder);
  your settings, saves and game files are left as they are. Not available
  during online play. **Open the release page** shows the release's notes.

**Dip Switches** change how the game itself behaves. Every switch is off by
default, so with none set the game plays exactly as on an Xbox. They take
effect immediately and are saved in the `[DipSwitches]` section of
`doa3_settings.ini`.

| Switch | When on |
| --- | --- |
| Random is default stage option | Stage Select opens with the cursor on Random (every mode, Tag and Team Battle included). A stage the game remembers (returning to Stage Select after a match) is kept. |
| Random includes alternate costume colors from disc | Random on Character Select can pick alternate colors and hairstyles, and Time Attack and Survival opponents can get them too. |
| Random includes costumes from storage | Random can pick custom costumes from the TDATA folder, and Time Attack and Survival opponents can get them too. |
| Players can select the alternate colors of the same costume | Both players can highlight the same costume as long as an alternate version is available and is unique enough. Alternates that only change the hairstyle count as the same costume. |
| Left Stick enabled for menu navigation | The left stick moves menu cursors as well as the directional pad. Fights are unchanged. |
| Fix World Map locations on Stage Select | Beach's marker on the Stage Select world map sits at Aqua Palace's location. This swaps the two locations. |
| Fix ledge fall damage on Lorelei | On Lorelei, a fighter knocked off a ledge by a throw or hold could take the wrong amount of damage from the fall. With the switch on, throws and holds do the intended damage. |
| Only show replay on final round | Only the round that decides a match shows the replay after the round ends. |
| Only show winner on final round | Only the round that decides a match shows the win pose after the round ends. |
| Unlock all characters, costumes and Theater movies | Every character, costume and Theater movie is available in the menus. Your save is not changed; turn it off to go back to what you have unlocked. The credits movie is not unlocked by this; it still depends on your own save. |
| Skip to Press Start screen at boot | NOW LOADING shows briefly in place of the legal text, and the TECMO logo, the Team NINJA movie and the first opening movie are skipped, so the game reaches PRESS START in moments. |

**DEAD OR ALIVE 3++**: only version 1.49 is supported. **Install DEAD OR
ALIVE 3++** takes the mod's disc image (its other files must be the DEAD OR
ALIVE 3 (JAPAN) disc's) or the mod team's release archive (`DOA3++v1_49.rar`)
and copies its own files into `HDD\D_3PP`, with its costumes when they are
included. **Import costumes** brings in the 3++ costumes on their own, from the
disc image, the release archive or `costumes.afs`. They appear on both game
versions: some as new X / Y / L options on the disc costumes, the rest as new
costume slots after any DEAD OR ALIVE 2 ULTIMATE ones. On DEAD OR ALIVE 3 (JAPAN), Tina's first
costume and its X option use 3++'s updated textures. Each row turns into a
**Remove** row once installed or imported.

**DEAD OR ALIVE 2 ULTIMATE**: **Import costumes** copies the costume
archives from your DOA2U disc image (about 800 MB). The costumes are
converted when first used and are listed after your unlocked DEAD OR ALIVE 3
costumes, with their alternates on X / Y / L.

**Logging**: **Write log files** writes `doa3_log.txt` next to the game for
bug reports, or `doa3_netplay_log.txt` during online play.

**Launch options**: `--version=<version>` starts a game version for that run
only, whatever **Game version** is set to: `japan` (or `3.1`) for DEAD OR
ALIVE 3 (JAPAN), `plus` (or `3++`) for DEAD OR ALIVE 3++. For example, a
desktop or Steam shortcut can start DEAD OR ALIVE 3++ directly. The **Game
version** row is locked while it is in use. If the version is not installed,
or the name is not one of these, the game says so and starts DEAD OR ALIVE 3
(JAPAN).

### Controls

- **Input only when focused**: ignore input while another window is active.
- While the menu is open, every player's controller operates it and the game
  sees no input. A player on the keyboard can use the keys they set for the
  D-pad (or left stick), A, B and the other buttons.
- **Screenshot key** (F12 by default): select it, then press the key to use
  (Escape cancels); **Delete** / **X** puts it back to F12. L3 + RB on a
  controller also takes a screenshot.
- **Players** — **Player 1–4**: each row shows the device that player uses and
  opens that player's screen:
  - **Input device** opens the list of devices (Automatic, None, Keyboard and
    each connected controller, numbered per model when more than one of a
    kind is connected). It shows which player has each controller; choosing
    one another player chose moves it to this player and leaves that player
    with None. Player 1 defaults to Automatic; Players 2–4 default to None.
  - **Xbox controller type**: Duke, Controller S or Fight Stick.
  - One row per control: select it, then press the key or control to use
    (Escape cancels). **Delete** / **X** or a right-click clears a binding.
  - **Reset to defaults** resets this player's bindings. A controller's
    defaults put White on LB and Black on RB. With **Keyboard** chosen, it
    loads a keyboard layout: W / A / S / D for the directional pad, Enter and
    Backspace for Start and Back, K / L over M / comma for X / Y over A / B,
    semicolon for Black, J for White, N and period for the left and right
    triggers, T / G / F / H for the left stick and the arrow keys for the
    right stick.

  Changes apply at once and are saved to `doa3_input.ini` with **Save** (or
  when you leave the player's screen with Escape / B).

**Controller shortcuts** (any connected controller, Xbox names; PlayStation:
L3 / R3 / L1 / R1 / Triangle):

| Buttons | Does |
| --- | --- |
| L3 + R3 | Open or close the Escape menu |
| L3 + RB | Take a screenshot |
| L3 + Y | Show or hide the performance overlay |

They don't fire while a binding is being captured, and they never reach the
game: while L3 is held, the game does not see L3, R3, R1 or Y on that
controller.

### Display

- **Window type** (windowed / borderless fullscreen) and **Monitor**.
- **Aspect ratio**: 4:3 (full screen or anamorphic), 16:9, 21:9 or 32:9.
- **Overscan**: Off (default) or 0.5% to 5.0% in 0.5% steps. Zooms the presented game image to
  simulate CRT overscan, hiding edge artifacts such as the original 1-pixel top
  and left UI gap without affecting menus or overlays.
- **Internal resolution**: 1x to 5x.
- **Reflection resolution**: 1x (the Xbox's own size, default), 2x, 4x or 8x
  sharper stage reflections such as Ice Cave's. Reflections drawn at the
  screen's size, such as Azuchi's, follow Internal resolution.
- **Movie range**: Limited (default) shows the movies as the Xbox does; Full
  gives deeper blacks and brighter whites.
- **Performance overlay** shows frame rate and frame times.

### Sound

- **Master volume**: the PC port's overall output level, applied after the
  game's own mix (including movies). 50% by default.
- **Output device**: the speakers or headphones the game plays through, or
  the system's default device (on Windows, the game follows a change of the
  default while it runs).
- **Game volume**: the game's own **Music**, **Sound effects** and **Voice**
  settings, the same as Options > Audio Setting, as bars in 1% steps. They
  are stored in the game's save the next time the game saves.
- **Streamer mode**: silences "Nine Lives", "Amazing" and "Home Tonight"
  wherever they play (opening, credits, sound test) and restores your music
  level afterwards. Your saved music volume is never changed.

### Photo Mode

- **Free camera**: close the menu to fly while the fight keeps running (game
  controls are paused while flying). Keyboard: W / A / S / D move, the mouse
  looks, E / Q up and down, Shift fast, Ctrl slow, Z / C roll (both together
  level the camera). Controller: left stick moves, right stick looks, RT / LT
  up and down, D-pad up fast, D-pad down slow, LB / RB roll (both together
  level it); the sticks follow the rolled view. **Camera speed** and **Near
  clip** adjust it; **Reset to game camera** returns to the game's view. Not
  available online.
- **Hide Player 1 / Player 2 / UI**: hide either fighter or the game's HUD and
  menus (Escape always opens this menu so you can bring them back).
- **Take screenshot** (or the screenshot key, F12 by default, set in
  **Controls**) saves a PNG at the render resolution, without this menu, to `Screenshots\`. A short notice in
  the corner confirms it was saved (it is never in the picture).

These last until the game is closed; **Reset to defaults** turns them all off.

### Sparring

Available in offline Sparring (grayed out elsewhere). In an online CO-OP
Sparring room, this screen has **Show Skill Info**, **Show Frame Meter** and
**Stagger Escape** only. Each player turns the panes on for their own screen:
turning one on does not turn it on for the other player. The CPU team's
Stagger Escape value is shared, and a change by either player applies to both
games a few frames later.

**Show Skill Info** (Off, Left or Right) shows a Skill Info pane for Player 1
(Left) or Player 2 (Right): the fighter's status (standing, crouching,
airborne, guarding, hit or critical stun, thrown, held, downed) and facing
direction; the current move's type and hit level; its startup, active,
recovery and total frames, for the move and for the whole string; the frame
**ADVANTAGE** after a hit, guard, critical stun (CR), throw, hold or
knockdown, counted live until both fighters can act; and the opponent's
critical-stun damage threshold. On guard, the advantage is green when the
attacker is ahead, blue from −4 to ±0 (−2 to ±0 if the attacker ends
crouching), and aqua at −5 (−3 crouching). The pane comes back when you
return to Sparring.

**Show Frame Meter** draws the last 160 frames of both fighters under the
Sparring HUD, one cell per frame, coloured by what each was doing: startup
(green), active (red), recovery (blue), hit stun (yellow), stun that can't be
held out of (amber), guarding (teal), knockdown (purple), down-attack window
(light purple), throw or hold (pink) and its escape window (light pink). Each
run of four or more frames of one colour shows its frame count at its end (a
run partly scrolled off the left keeps its full count). The meter stops after
ten frames in which neither fighter is doing anything, and starts over with
the next action. The line under it gives the last attack's startup, total
frames and advantage. Like Skill Info, it comes back when you return to
Sparring.

**Dummy recording**: three slots record up to ten seconds of dummy input
each; play a slot once or on a loop. **Record dummy** temporarily gives you
control of the dummy with your normal bindings; **Escape** finishes the
recording or stops playback. Directions play back relative to the dummy's
facing, so forward stays forward after the fighters switch sides. Recordings
last for the current Sparring session. Guard, counter-action and counter-hit
settings stay in the game's own Sparring pause menu.

**Second controller** lets another controller (any Player port other than
yours) drive the dummy; it returns to the CPU when that controller is
unplugged or while a recording plays or records. It works with the Escape
menu open. In Tag Sparring it drives your tag partner instead, as when two
players share a team in Tag Battle, so two people can practice tag combos
together.

**Stagger Escape** shows each fighter's critical-stun mash value as 0–100 %
(how fast a critical stun or guard break plays out). **Hold Fighter 1 / 2**
fixes the value (set on the row under it) at the start of every frame, for the human player or the dummy, CPU or not.

### Online

Netplay uses rollback netcode: each game runs ahead on its own inputs and
corrects itself when the other players' inputs arrive, so local controls stay
responsive. Input delay is chosen automatically from the connection. Every
player needs the same version of the application and the same game files.

- **Online name**: the name the others see in rooms, on the player cards and
  over your fighter.
- **Create room**: the room type (VS Singles, VS Tag, CO-OP Time Attack,
  CO-OP Survival, Sparring or Free Play), 2 to 4 players where the mode
  allows, and Public or Private (a 4-digit PIN). With DEAD OR ALIVE 3++
  installed, a **Game version** row picks the version the room plays; it
  starts on the version you're playing and can't be changed later in the
  room's options. Your room code is copied to the clipboard to give to the
  others.
- **Enter code**: join or watch a room by its code. The room list below shows
  open public rooms (**Join**) and matches in progress (**Watch**), public
  rooms first, with each room's game version and players. It shows six rooms
  at a time; with more, a scroll bar appears beside it, and the mouse wheel
  scrolls it. A room of another game version you have installed can be
  joined too.
- Without an online name, **Create room**, **Enter code** and joining from the
  list open the name screen first; once you save a name, it carries on to what
  you chose.
- **Replays**: saved sessions to play back. **Auto-save replays** saves every
  netplay session to the `Replays` folder.
- **Notifications** (on by default): while you play offline, a notice at the
  bottom right (with the coin sound) tells you when someone creates a public
  room you can join.

While you host a room, a notice at the bottom of the screen tells you when a
player joins, gets ready or leaves.

The room screen shows the room code (with a copy button), the room's type and
privacy, and a card per player: their name, Ready / Not ready, their
connection (wired or Wi-Fi) and ping, and tags for players who have the
DOA2U (**2U**) or 3++ (**3++**) costumes imported. Imported costumes are used
in a session only when every player has them. The host can change **Room
options** (Y) and kick players, and presses **Start netplay** once everyone is
ready: every game restarts and plays from boot together, in a separate save
folder (`HDD\NETPLAY`).

While watching a match or a replay, Space / A pauses, Right / RT steps a frame
while paused, and holding Right / RT fast-forwards. A spectator can save the
match as a replay. In an online match, while spectating or in a replay, the
Escape menu's speaker button shows **Master volume** and **Output device**,
and the **i** button at the far left shows or hides the info bar. If online play does not
connect on Windows, allow `DOA3.exe` through Windows Firewall (Private and
Public networks).

## Changes to the game

These are always on:

- **Random before Ein is unlocked.** Random appears on every Character Select
  that has it (all but Story mode) from the start. Until Ein is unlocked his
  slot shows a lock and cannot be chosen, and Random never picks him.
- **Movies default to 16:9.** Movies default to 16:9 aspect ratio when
  creating the save file. This option can be changed in the game's Options'
  Video settings. Note: This does not affect 4:3 (Fullscreen) aspect ratio
  where the FMVs will play in their native 4:3 resolution.
- **Imported costumes.** DEAD OR ALIVE 2 ULTIMATE and DEAD OR ALIVE 3++
  costumes take the costume slots after the disc's (and their alternates the
  free X / Y / L options), and play their costume's intros and win poses
  like the matching disc costumes.
- **Storage costumes (TDATA).** (1) Each character's costume limit was
  increased from 9 to 99. (2) Any costume can be given additional color
  options by adding `.X`, `.Y` or `.L` before the extension of the costume's
  files (for example `aya01.Y.xpr` and `aya01.Y.cat`), selected with X, Y or
  L+A on Character Select. Both the `.xpr` and the `.cat` file are needed.

## Building

**Windows**: requires Visual Studio 2022 (C11) and CMake 3.20 or newer.

```bash
cmake -S doa3 -B doa3/build
cmake --build doa3/build --config Release --target doa3
```

The executable is written to `doa3/build/release/DOA3.exe`.

**Linux**: requires a C/C++ toolchain, CMake, Ninja, Meson and the X11,
Wayland, audio and udev development packages (the list the release workflow
installs on Ubuntu 24.04 is in `.github/workflows/release.yml`). The script
downloads and builds SDL3, glslang, vkd3d-shader and DXVK-Native, then the
game:

```bash
./doa3/tools/build_linux.sh --package DOA3-linux-x64.tar.gz
```

The game and its `lib` folder are staged in `~/.cache/doa3-stage` and packed
into the archive given. Run `./doa3/tools/build_linux.sh` alone to build
without packing.

## Reporting bugs and contributing

If **Save** doesn't stick, or the game warns that it cannot write to its
folder, move the game's folder somewhere you own (not Program Files or a
synced OneDrive folder), or allow `DOA3.exe` in Windows Security >
Ransomware protection > Controlled folder access or in your antivirus.

Please open an issue with steps to reproduce. Turn on **Game > Logging >
Write log files** first and attach `doa3_log.txt` (for an online problem,
`doa3_netplay_log.txt`, from every player if possible). Copy it before
relaunching, since a new launch replaces it. Pull requests are welcome.

## Credits

- [parkerallan/doa3-recomp](https://github.com/parkerallan/doa3-recomp) — the
  original Dead or Alive 3 recompilation this fork is based on.
- **Ned Heller (sp00nz)** — [xboxrecomp](https://github.com/sp00nznet/xboxrecomp),
  the static recompilation toolkit the project started from (x86→C lifter,
  XBE parser, kernel layer, D3D8→D3D11 layer, NV2A translator), and
  [burnout3](https://github.com/sp00nznet/burnout3), the first static
  recompilation of a retail Xbox game, from which the NV2A push-buffer
  translator comes.
- [SkillerCMP/xemu-Cheats](https://github.com/SkillerCMP/xemu-Cheats) — the
  xemu build used as the debugging reference for this fork, running the game
  side by side with the port to compare behavior.
- **NoRain** — [Shizzo2U](https://github.com/NoRain211/Shizzo2U), the
  DEAD OR ALIVE 2 ULTIMATE recompilation whose Skill Info and Frame Meter
  panes ours started from: their visual design and the frame meter's layout
  were ported with permission.
- [Cxbx-Reloaded](https://github.com/Cxbx-Reloaded/Cxbx-Reloaded) — used as a
  debugging reference for the original port.
- [xemu](https://github.com/xemu-project/xemu) — NV2A documentation and code
  for texture unswizzling.
- [Xbox Dev Wiki](https://xboxdevwiki.net) — XBE format, kernel exports, NV2A
  registers.
- Third-party libraries: [Dear ImGui](https://github.com/ocornut/imgui),
  [GekkoNet](https://github.com/HeatXD/GekkoNet),
  [miniupnpc](https://github.com/miniupnp/miniupnp),
  [miniz](https://github.com/richgel999/miniz),
  [OpenAL Soft](https://github.com/kcat/openal-soft),
  [pl_mpeg](https://github.com/phoboslab/pl_mpeg),
  [stb_image_write](https://github.com/nothings/stb) and
  [UnRAR](https://www.rarlab.com/rar_add.htm); on Linux,
  [SDL3](https://github.com/libsdl-org/SDL),
  [DXVK-Native](https://github.com/doitsujin/dxvk) and
  [vkd3d-shader](https://gitlab.winehq.org/wine/vkd3d); the menu's
  [Poppins](https://github.com/itfoundry/Poppins) font (SIL Open Font License,
  `doa3/third_party/fonts`).

## Legal

This project is not affiliated with, endorsed by or sponsored by Koei Tecmo,
Team Ninja or Microsoft. *Dead or Alive* and all related names, characters,
artwork, music and other game content are the property of their respective
owners. This repository contains no game assets, data files or disc images;
you must supply your own legally obtained copy of the game. The project's
license grants no rights to the game or its content.

## License

The original source code in this repository is released under the
[MIT License](LICENSE). Code derived from xemu keeps its original license,
LGPL-2.1-or-later, as noted in those files' headers. Third-party libraries in
`doa3/third_party` remain under their own licenses, included with each
library. OpenAL Soft (LGPL-2.1) is linked statically into the game; its
complete source is in `doa3/third_party/openal-soft`, so the executable can
be rebuilt against a modified copy. miniz (MIT), which unpacks downloaded
updates, is in `doa3/third_party/miniz`.

The Linux build also uses libraries that are not in this repository:
`doa3/tools/build_linux.sh` downloads their source at the versions it names
and builds them. SDL3 (zlib license) and DXVK-Native (zlib license) ship as
shared libraries in the release's `lib` folder. vkd3d-shader (LGPL-2.1 or
later; vkd3d 1.19, source at
<https://dl.winehq.org/vkd3d/source/vkd3d-1.19.tar.xz>) is linked statically
into `DOA3`; to use a modified copy, replace `lib/libvkd3d-shader.a` in the
script's dependency folder (`~/.local/doa3-deps` by default) with your build
of it and run the script again. UnRAR, which reads the DEAD OR ALIVE 3++
release archive, is freeware under its own license
(`doa3/third_party/unrar/license.txt`), not an open-source one: it may be used
to read RAR archives, but not to make a RAR-compatible archiver.
