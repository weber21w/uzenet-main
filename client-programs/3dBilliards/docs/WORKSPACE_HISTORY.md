This is archival development history from the original Uzebox workspace.
Use the project README for this standalone repository build.

# Uze8Ball: SPI-RAM bitmap renderer

Current builds use a 192×136, 16-colour bitmap in SPI RAM. The renderer updates
only changed regions of a hidden frame and publishes the completed frame at
vertical blank. All sixteen balls retain integer-pixel positions; there is no
sprite admission budget, axis snapping, or rotation of visibility priorities.
**128 KiB SPI RAM is required.** All runtime assets remain inside one padded
`.uze`; no separate SD data files are required.

[Build 7](https://uzenet.us/downloads/uze8ball-build7/UZE8BALL.UZE) now includes six Instructions pages,
a cleaner gameplay HUD, and a pre-match card showing both saved Uzenet player
names. The two consoles synchronize after the card before starting play. These
changes are published on [uzenet.us](https://uzenet.us/roms.html#uze8ball). Build 6 remains archived. See
[instructions, names and validation](docs/ITERATION56_INSTRUCTIONS_AND_NAMES.md).

Physics uses a fixed 22 Hz timestep with rational pacing on the 60 Hz display.
Collision substeps, spin, jumping, called pockets, sound, and race scoring remain.
Online physics uses confirmed input blocks with an overlapping next input
exchange and state checks. Network service continues independently while the
simulation waits for its next tick. Inputs are never predicted.

[Download build 6](https://uzenet.us/downloads/uze8ball-build6/UZE8BALL.UZE)
is published on [uzenet.us](https://uzenet.us/roms.html#uze8ball). Copy only
the `.uze` to the SD card; 128 KiB SPI RAM is required. Two current-firmware
AVR copies completed a legal live match, 1–0 in twelve shots, with every shot
passing timing checks. Mouse input has emulator serial-packet coverage; physical
Hyperkin/SuperMouse hardware remains untested.

The build 6 cartridge has a title menu, Hyperkin-compatible mouse input,
and SuperMouse support. Single-player sessions combine both ports; local
two-player play assigns port 1 to P1 and port 2 to P2. Joypads and mice can be
used together. See [mouse controls and validation](docs/ITERATION55_TITLE_AND_MOUSE.md).

The working cartridge now includes a clearer turn/score/balls-left HUD,
quarter-degree aiming, revised impact sounds, a practice editor with exact
shot retries, and a result panel with one-button next-rack/rematch controls.
See [controls and validation](docs/ITERATION54_GAME_POLISH.md).

The working cartridge adds clearer ball groups and finer joypad aiming.
Solids retain a coloured face with a small highlight; stripes retain white caps
in every rolling pose. Tap Left/Right for one degree; holding repeats after a
200 ms pause at 15 degrees/second. Hold A with Left/Right for 0.25-degree
adjustments, or hold B for a fast sweep.
See the [local single-file cartridge](default/Uze8Ball.uze),
[before/after art preview](docs/previews/iteration52_ball_comparison.gif), and
[validation notes](docs/ITERATION52_BALL_READABILITY_AND_AIM.md).

The working SPI table now has darker walnut rails, green cushion lips, smaller
ivory diamonds and a clean felt surface. Pocket openings and the playing-area
footprint are preserved pixel for pixel. See the
[table comparison](docs/previews/iteration53_table_racked_comparison.png) and
[table validation](docs/ITERATION53_TABLE_FINISH.md).

The archived build 5 predates these changes:
[Download build 5: corrected pockets and collisions](https://uzenet.us/downloads/uze8ball-build5/UZE8BALL.UZE).
All six capture/drop targets now line up with the black wells. Cushion mouths
are open at those pockets, jaws remain outside the felt, and departing balls
receive no extra jaw reflection. Contacts resolve after movement, with up to
four substeps for nearby fast-closing pairs.

Two AVR emulations completed a race-to-three on uzenet.us using the published
build: 3–1 across 45 controller-driven shots, with four legal called-eight
finishes. Every shot passed timing checks; maximum phase lag was three video
fields (50 ms). The full-power break ran 10.72 seconds for 10.72 seconds of
simulation. Review covered 98,921 native video fields and found no unexplained
pocket flicker or isolated mass ball dropouts. Another 8,820 glancing, spin,
jaw and rail contact cases passed. Physical hardware remains untested.

See the [six pocket-entry closeups](https://uzenet.us/downloads/uze8ball-build5/pocket-entries.gif)
(host physics and SPI-compositor fixtures),
[actual AVR motion capture](https://uzenet.us/downloads/uze8ball-build5/motion.mp4),
[extended match receipt](https://uzenet.us/downloads/uze8ball-build5-race3/validation.json),
[video review](https://uzenet.us/downloads/uze8ball-build5-race3/video-analysis.json), and
[full match recording](https://uzenet.us/downloads/uze8ball-build5-race3/full-match-player-1.MP4).
Earlier [SPI build 4](https://uzenet.us/downloads/uze8ball-build4/UZE8BALL.UZE) and
[Mode 13 build 3](https://uzenet.us/downloads/uze8ball-build3/UZE8BALL.UZE) remain archived.

Build the local/online cartridge for current UART v4 Uzenet firmware:

```sh
cd default
make uzenet
```

`make` builds the local two-player version. The older Mode 13 profiles remain
available explicitly through `make BITMAP=0 ...` (for example, `make BITMAP=0 cpu`).
They are diagnostic/archive profiles and do not use the new bitmap renderer.

Configure the dongle with UNTool. Both players need the same complete cartridge
and race setting. Up/Down selects LOCAL MATCH, ONLINE MATCH, PRACTICE, RACE
or CONTROLS; Left/Right changes the race; Start/Y confirms. A mouse moves the
selection vertically and left-click confirms. Either controller port can control
a console's assigned online seat. P1 breaks first; the active player owns aiming, pause, break
choices and rack continuation. B leaves matchmaking; B+Select leaves a live
session locally. A disconnected peer stops play.

Practice uses a SNES-compatible pad: L/R chooses a ball, D-pad moves its preview,
Y places it, B hides it, Select clears the object balls, and X returns to aiming.
After a shot, Y restores its exact starting layout and settings, X opens the
editor, or A continues from the resulting position. L also restores the last
shot while aiming; paused practice offers Y to retry. Practice does not score
matches. PRACTICE is an option on both SPI title profiles. With a mouse,
right-click in the editor for next/hide/clear/aim options.

Validation commands:

```sh
sh tools/run_host_tests.sh
sh tools/run_geometry_tests.sh
sh tools/run_uzenet_tests.sh
sh tools/run_bitmap_tests.sh
```

See [pocket and collision corrections](docs/ITERATION51_POCKET_GEOMETRY.md) and
[SPI bitmap implementation and validation](docs/ITERATION50_SPI_BITMAP.md).
The earlier [motion work](docs/ITERATION49_MOTION_AND_FLICKER.md) and
[Uzenet protocol introduction](docs/ITERATION47_UZENET.md) remain historical
references. Physical hardware testing is still outstanding.

# Uze8Ball iteration 46

This revision replaces the default live-ball sprite layout with tile-aligned
7x7 ball frames. Every full-size ball now consumes exactly one Mode 13 RAM tile
instead of one to four, so the balanced 16-tile profile can display the cue
ball and all 15 object balls simultaneously during a break.

The original 8x8, 32-frame stripe artwork remains available with `make
fidelity`. The default low-flicker profile retains eight stripe orientations,
four spot orientations, and a matching pre-break static rack. Position is
quantized by at most three pixels to keep each descriptor tile-aligned.

Build the recommended profile with:

```sh
cd uzebox/demos/Uze8Ball/default
make clean && make balanced
```

See `docs/ITERATION46_ONE_TILE_LIVE_BALLS.md`.

# Uze8Ball iteration 41

This revision adds a visible Mode 13 cue stick and a short power-dependent
stroke animation before the existing shot physics begin.

- 16 cue-tip orientations and 8 shared shaft orientations
- two-segment cue in balanced profiles; one segment in low-overlay safe builds
- seven-frame pullback/strike sequence
- cue SFX and ball velocity begin at contact
- pause-safe shot state
- `make nocue` compiles out the 768-byte cue asset and restores immediate shots
- exact-palette aiming and strike previews are included in `docs/previews/`

The project continues to use the repaired stock global Mode 13 and the stock
Uzebox linker script.

# Uze8Ball iteration 39

This revision fixes GNU Make attempting to parse the generated Mode 13 linker script as a dependency file. Only `dep/*.d` files are now included; `dep/uzebox_mode13_linkscript.x` is passed solely to AVR-GCC with `-T`.

# Uze8Ball iteration 36 — optional CPU combination shots

This version uses the corrected global `kernel/videoMode13` implementation.
There is no game-local video-mode override. Copy `Uze8Ball/` directly into
`uzebox/demos/` after updating the kernel branch containing the repaired
Mode 13 non-scrolling path.


## Game shell

- Persistent title screen with a racked-table preview
- `START` or `Y`: begin a two-player local match
- `SELECT`: controls page
- `START` during play: pause or resume, including while balls are moving
- `SELECT` while paused: abandon the rack and return to the title

## Build

```sh
cd uzebox/demos/Uze8Ball/default
make clean && make safe
```

After confirming stable video and sufficient stack headroom:

```sh
make balanced
```

The build uses:

```text
VIDEO_MODE=13
SCROLLING=0
VRAM_TILES_H=24
SCREEN_TILES_V=17
EXTENDED_PALETTE=1
```

`make safe` uses eight Mode 13 RAM tiles. `make balanced` uses sixteen.

## Called-pocket 8-ball rules

Once a player has cleared their solids or stripes, the game enters a
six-pocket selector before each 8-ball attempt.

- D-pad: move clockwise or counter-clockwise around the pockets
- Y: confirm the selected pocket
- The aiming HUD retains the compact pocket code: TL, TM, TR, BR, BM, or BL
- Pocketing the 8-ball in the called pocket wins if the shot is otherwise legal
- Pocketing it in another pocket, or without a valid call, loses
- A four-dot marker surrounds the selected pocket during selection

## Current simulation

The game includes adjustable shot power, top/back/side English, cue elevation,
jump and masse behavior, finite cushion height, rail hops, off-table events,
miscues, scoop and push fouls, adaptive high-speed substeps, ball-in-hand,
open-table group assignment, break validation, spherical ball rotation, and
Mode 13 RAM-tile budgeting.

Run the host regression suite with:

```sh
sh tools/run_host_tests.sh
```

## Iteration 25 build fix

The game now matches the updated Mode 13 API for both scrolling and non-scrolling builds. With `SCROLLING=0`, it no longer references scrolling-only `ScreenType` fields or `SetScrolling()`.
## Iteration 26 stock kernel integration

The Makefile now uses the normal five-object Uzebox kernel build, including
`uzeboxVideoEngine.o`. This is the object that includes the selected Mode 13 C
implementation and supplies its callbacks, palette API, sprite restore state,
and video-engine integration.

There are no renamed `vm13*` kernel objects and no game-local Mode 13 source
override. The obsolete forced placement of `PoolTableTiles` at flash address
`0x0100` has also been removed.


## Iteration 27 game-shell update

`GS_MENU` is now a real persistent title state rather than a one-frame routing
stub. A controls page and simulation-safe pause state were added without an
additional frame buffer or duplicate rack state.

## Iteration 28 break-rule update

The break no longer treats a pocketed 8-ball as an immediate early loss.

- Clean 8-ball on the break: the breaker may press `Y` to spot the 8-ball and
  accept the table, or `START` to rerack and break again.
- 8-ball plus scratch: the incoming player may spot the 8-ball and take cue-ball
  placement behind the head string, or rerack and break.
- 8-ball plus another break foul: the incoming player may spot the 8-ball and
  take unrestricted ball in hand, or rerack and break.
- Illegal break without a scratch: the incoming player may accept the table as
  it lies or rerack and become the breaker.
- The 8-ball is spotted on the foot spot. If occupied, the game searches the
  long string toward the foot rail first and then toward the head rail.

The rack reset now also clears stale ball-in-hand state. The new host regression
covers all break choices, 8-ball respotting, and breaker ownership after a
rerack.


## Iteration 29 visual/palette update

- Added one shared, exact 15-entry BBGGGRRR palette source.
- Removed duplicate palette entries and reassigned the recovered colors to the
  HUD/table presentation.
- Changed the rail art to continuous wood bands with occasional white table
  diamonds.
- Hid RAM-tile diagnostic counters from normal builds; use `make debughud` to
  enable them.
- Added `tools/render_mode13_previews.py`, which renders the actual VRAM, ROM
  tiles, sprite banks, and palette into reproducible PNG previews.
- The generated title, aim, and English previews contain only colors from the
  installed Mode 13 palette.

Preview generation requires Python and Pillow:

```sh
python3 tools/render_mode13_previews.py
```

## Iteration 30 pocket-art update

- Rebuilt all four corner pockets as 2x2-tile assemblies instead of a single
  cramped 8x8 corner tile.
- Split each side pocket into distinct left/right halves so the opening is one
  continuous 16-pixel mouth rather than two separate notches.
- Added a black pocket well, dark blue-grey leather liner, and tan jaw accents
  using only the existing Mode 13 palette.
- The larger pocket art costs 12 additional ROM tiles (384 bytes) and no SRAM,
  sprite slots, or RAM tiles.
- Updated the exact-palette previews and added a table-only pocket preview.

## Iteration 31: supplied pocket art

The six Mode 13 pocket assemblies now reproduce the supplied palette-exact pocket edits pixel for
pixel. Corner jaws transition more cleanly into the felt, and both side pockets have a more readable
edge lip. Run `python3 tools/verify_pocket_art.py` after regenerating previews.


## Iteration 32: ball readability and static rack

- Added a one-pixel dark contour to all 401 compact ball frames, including every
  stripe rotation, solid/8-ball spot orientation, cue ball, and pocket-drop
  shrink frame. The contour uses existing palette entry 1, so there is no new
  palette color and no increase in sprite ROM size.
- The 15-ball opening rack is now precomposed into a fixed Mode 13 background
  patch while it is stationary. It is used on the title screen and throughout
  cue placement, aiming, English, and elevation setup before the break.
- The static rack uses 18 unique 8x8 ROM tiles plus a 36-byte tile map
  (approximately 612 bytes of flash) and consumes no SRAM, sprite descriptors,
  or Mode 13 RAM tiles.
- Object-ball sprites replace the background rack on the first physics frame,
  so break motion and spherical rotations continue through the normal renderer.
- Added deterministic regeneration and verification tools:

```sh
python3 tools/apply_ball_outlines.py
python3 tools/verify_ball_art.py
python3 tools/gen_static_rack_tiles.py --check
```

The static rack removes the missing/rotating subset of balls that appeared when
the 16-tile hardware profile tried to render all 15 touching object balls as
dynamic sprites before the break.

## Iteration 33: queued sound effects

- Added cue, ball-contact, rail, pocket, menu, foul, and win/loss effects.
- Cue volume follows shot power; collision volumes follow impact speed.
- Collision storms are coalesced to the loudest ball and rail events per frame,
  preventing a break from repeatedly restarting the same patch.
- The default build uses the stock four-channel inline mixer with PCM disabled,
  avoiding the VSync mix buffer while retaining wavetable and noise effects.
- Unused tremolo, slide, loop, and channel-expression patch features are
  compiled out.
- Use `make silent` for an audio-disabled diagnostic build.

## Iteration 34: optional single-player CPU

A compact player-two CPU can now be enabled without changing the normal
flash-safe two-player build.

Build the existing two-player version as before:

```sh
make clean && make safe
```

Build the CPU profile with audio disabled and the safer eight-RAM-tile budget
first:

```sh
make cpu-safe
```

Then test the full CPU/audio profile if the reported program size fits:

```sh
make cpu
```

When `POOL_CPU_PLAYER=1`, left/right on the title screen switches between
`1P VS CPU` and `TWO PLAYER` before starting the rack.

The CPU opponent:

- selects only legal solids, stripes, or the 8-ball for its current group;
- scores every legal ball against all six pockets;
- calculates a ghost-ball contact point rather than aiming at object-ball
  centres;
- penalizes visibly obstructed cue and object-ball lanes using four compact
  samples per lane;
- adjusts power from the total cue/object travel distance;
- automatically places the cue ball after a foul;
- calls a pocket when shooting the 8-ball;
- handles breaks and incoming-player break options;
- displays its selected guide for 36 frames before shooting.

This began as a deliberately compact direct-pot heuristic opponent. Iteration
35 added one-cushion banks and legal safeties; iteration 36 adds an alternative
combination-shot profile. It still does not search cue-ball kicks, spin, jump,
masse, or multi-shot position-play trees.

The iteration-34 direct-pot CPU measured approximately 3,041 bytes of extra
flash-like application code and three bytes of static SRAM in the directional
audit. Iteration 35 adds one persistent target index; bank-search code is
compile-time optional. The official AVR-GCC linked `avr-size` result is
authoritative, which is why CPU support remains a separate profile.

A palette-accurate CPU planning preview is generated as:

```text
docs/previews/cpu_actual_mode13.png
```

## Iteration 35: CPU bank shots and legal safeties

The optional CPU now prefers clear direct pots, then searches one-cushion
object-ball banks using reflected-pocket geometry. Bank candidates reject
cushion points inside pocket openings and validate the cue, inbound object, and
outbound object paths. During the think pause, the HUD identifies a bank shot
and the table shows the selected object route through the cushion contact to
the pocket.

The old arbitrary zero-degree fallback has been replaced with a legal safety
planner. It tries to contact a legal object ball and drive it to a safe cushion
section; in a complete snooker it aims at the least-obstructed legal target.

CPU bank search is optional at compile time:

```sh
make cpu-safe        # banks enabled, audio disabled, 8 RAM tiles
make cpu             # banks enabled, audio enabled, 16 RAM tiles
make cpu-basic-safe  # corrected safety planner, banks omitted
make cpu-basic       # corrected safety planner, banks omitted
```

The two-player targets do not include CPU code. Bank planning adds one
persistent byte for the selected object-ball index and reuses existing
placement and called-pocket fields for the visible bank route.

An exact-palette host preview is generated as:

```text
docs/previews/cpu_bank_actual_mode13.png
```


## Iteration 36: optional CPU combination shots

The CPU can now calculate a legal first ball into a second legal ball and send
the second ball toward a pocket. It computes both ghost/contact positions and
rejects candidates when the cue, first-object, or second-object lane is
blocked. Direct pots remain preferred.

Combination support is separate from bank-shot support because both together
may exceed the remaining ATmega644 flash budget:

```sh
make cpu-safe          # direct pots + banks + safeties
make cpu-combo-safe    # direct pots + combinations + safeties
make cpu-basic-safe    # direct pots + safeties only
make cpu-full-safe     # banks + combinations; diagnostic size test
```

Audio-enabled counterparts are `make cpu`, `make cpu-combo`, and
`make cpu-basic`. During a planned combination the HUD displays
`CPU COMBO SHOT` and draws both object-ball route segments.

Combination support adds one persistent CPU-only byte. A directional object
audit puts the full bank-plus-combination planner roughly 3 KiB above the
bank-only planner; use the linked `avr-size` output to decide which CPU profile
fits your branch.

See `docs/ITERATION36_CPU_COMBINATIONS.md` for geometry, build profiles, and
current limitations. The palette-accurate preview is generated as:

```text
docs/previews/cpu_combo_actual_mode13.png
```

## Iteration 37: corrected non-scrolling Mode 13 ROM tile placement

The Cuzebox screen full of stable random pixels was caused by the background
tile table being linked outside Mode 13's required flash page.  `PoolTableTiles`
is again placed at flash byte `0x0100` through `.uze_progmem_origin`, and the
build now fails if the linked address is anything else.

After building, verify with:

```sh
make verify-rom-page
```

Expected output begins with `PoolTableTiles address=0x00000100`.


## Iteration 38: corrected Mode 13 linker-page alignment

The iteration 37 address check exposed `PoolTableTiles` at `0x0400`. That was
caused by applying `aligned(256)` to the AVR program-memory C object. Iteration
38 removes that attribute and generates a linker script from the stock Uzebox
script with `.uze_progmem_origin` explicitly aligned to `0x0100`. The global
stock Mode 13 sources are still used. The build continues to fail if the final
table address is not exactly `0x00000100`.

```sh
cd default
make clean && make safe
```


## Iteration 40: stock linker with full non-scrolling tile pointer

The updated global Mode 13 non-scrolling renderer now loads both bytes from
`SetTileTable()`. Iterations 37-39 incorrectly retained the old `0x0100` ROM
page assumption after that kernel repair. This iteration removes the generated
linker script, the `.uze_progmem_origin` placement, and the fixed-address check.

`PoolTableTiles` is again an ordinary `PROGMEM` object and the game links with
`kernel/uzebox_linkscript.x`. `make verify-tree` confirms that the installed
Mode 13 core contains the full-pointer loads before compiling the game.

```sh
cd default
make clean && make safe
make verify-rom-table
```

The printed tile-table address is informational and does not need to be
`0x0100`.


## Iteration 42: non-scrolling Mode 13 shared-page correction

The emulator corruption was caused by treating the repaired non-scrolling
renderer as if it consumed an arbitrary full flash pointer. Its scanline path
still ignores the table pointer low byte and shares high page `0x01` with
`ram_tiles`, so the background table must start at flash `0x0100`.

This build keeps the stock Uzebox linker script. `mode13_page_anchor.S` adds a
zero-byte `.balign 256` input section immediately before `PoolTableTiles`; the
stock `.uze_progmem_origin` output section therefore begins at `0x0100` without
a local linker-script copy or flash padding. The AVR link refuses to package
the game unless `PoolTableTiles` is exactly at `0x00000100`.

## Iteration 43: race-to match scoring

The game now supports complete race-to matches instead of treating every rack
as a separate match. On the title screen, Up/Down selects race to 1, 3, or 5.
CPU builds retain Left/Right for selecting one-player or two-player mode.

The current rack score is shown in the live HUD as `0V0`. After a rack, Start
continues to the next rack with an alternating breaker. Once either player
reaches the selected race length, Start begins a fresh match and resets the
score. Rules-driven reracks preserve the selected breaker and do not disturb
the normal alternation sequence.

The feature costs five bytes of persistent SRAM and does not allocate any
additional graphics, RAM tiles, or sprite descriptors. See
`docs/ITERATION43_MATCH_SCORING.md`.

## Iteration 44: Mode 13 background conversion fix

Extended-palette Mode 13 background tiles do not use ordinary packed 4bpp.
Each two-pixel byte indexes the kernel's 256-byte palette LUT. Earlier host
previews decoded ordinary nibbles directly, so they looked correct while the
emulator displayed corrupted colors and patterns.

Iteration 44 generates the exact pair-encoding macros from the active kernel's
`videoMode13/paletteTable.h`, applies them to every table/HUD/static-rack byte,
and updates the preview renderer to decode the real encoded format. Sprite
banks remain ordinary 4bpp, as required by `BlitSpriteExtended()`.

Verify the conversion with:

```sh
cd default
make verify-mode13-packing
```

The conversion test compares all 2,848 background bytes against the kernel
lookup table. See `docs/ITERATION44_MODE13_BACKGROUND_ENCODING.md`.
