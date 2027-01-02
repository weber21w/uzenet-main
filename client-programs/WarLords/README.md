# Enhanced WarLords for Uzebox

The four-sided Mode 3 version now plays complete local and four-player UzeNet rounds using the
existing fort, lord, shield and sound-effect artwork. Four independently
controlled shields follow mirrored paths around the angled forts. Balls break
individual bricks; an exposed lord is eliminated when hit. The last surviving
lord wins a point, and START begins another round with the scores retained.

## Play

[Play WarLords in your browser](https://uzenet.us/try/?rom=WARLORD2).
Click **Load selected game**, click the game canvas, then press **Enter**.
The published build is recorded in `tests/publication.json`.

Choose **NEO** or **CLASSIC**, then **LOCAL BATTLE**, **UZENET 1 LOCAL**, or
**UZENET 2 LOCAL**. Neo is the initial default; B returns from the play-mode
screen to arena selection.
Online play fills a four-seat room using the custom firmware; one or two local
players can join from each console. See [NETWORKING.md](NETWORKING.md) for ball
authority, damage synchronization and latency behavior.

For local play, select a fort with
UP/DOWN and change its controller with LEFT/RIGHT or START:

- **P1 / P2:** the first or second physical controller port. Each port can use
  a joypad or SNES mouse. A port can control only one fort.
- **CPU:** a bot with the same four-position-step speed limit as a joypad,
  delayed observations, imperfect aim, and a pause before reversing direction.
- **OFF:** remove that fort's bricks and lord. Enable at least two forts.

Select START BATTLE. In Neo, red defends the top, green the left, purple the
right, and blue the bottom. In Classic, red is top left, green top right,
purple bottom left, and blue bottom right. Classic uses LEFT/RIGHT or mouse X
for every shield, wrapping around the two exposed sides of its corner castle. In Neo, LEFT/RIGHT or mouse X moves a top/bottom shield;
UP/DOWN or mouse Y moves a left/right shield. Small mouse movements stay
proportional; fast movements share the joypad speed cap and are not queued.

The opening serve takes one second. Extra balls enter 45, 90 and 150 seconds
after the opening serve, if the center is clear. Eliminations can introduce
revenge balls earlier: a defeated player keeps their shield and sends a ball
back into the fight. Fire buttons do not shoot anything.

After a win, START/left-click plays another round and B/right-click changes
seats. START+SELECT, or both buttons on the first mouse, returns to setup during
a round. The first controller port operates menus.

## Arenas

Classic follows the corner-castle layout and wraparound shield movement of the
user-supplied Atari 2600 reference ROM. Three brick courses form each L-shaped
castle, with a beveled outer tip and equal 38-brick defenses for all four seats.
Shields follow the exposed vertical and horizontal faces with a short beveled
turn between them. Serves head toward a randomly selected surviving corner.
Neo retains the existing side-centered forts and five-section shield paths.

Both arenas use the improved contact/aiming model, current bot behavior,
automatic serves, gradual multiball schedule and UzeNet rules. Classic selection
covers the arena layout and movement; the original game's 23 variations and
button-held catch/throw options are not added by this update. The original
[Atari manual](https://www.atariage.com/2600/manuals_old/warlords.html) describes
those variations. Reference identification is retained in
`tests/classic-reference.json`; the reference ROM is not a runtime dependency.

Arena choice changes the matchmaking compatibility value and the state capsule's
arena tag. Classic and Neo clients cannot enter the same compatible match or
apply each other's game-state capsules. Both support two local seats per console.

## Shield feel

Every shield path section uses the same contact-offset aiming: a center hit
returns along the outward normal, and edge hits steer up to 45 degrees to either
side. Return speed follows the incoming ball, rounded to 1/16 pixel per field and
bounded between 2.25 and 4 pixels per field. Aiming does not add speed on each hit.

Contacts use the ball's circle against an oriented 8-by-6-pixel shield, with
rounded contact regions at the corners.
Empty outer corners and backside approaches do not count as saves. Successful
contacts separate the ball toward the arena, avoiding repeated overlap hits.
Joypad speed, proportional mouse handling, bots and multiball timing are retained.
Network reachability checks still apply before a contact can become a save.

## Build and install

From `client-programs/WarLords` in this repository, with an `uzebox-master`
checkout beside the repository:

```sh
make
make check
```

Another kernel and host-tool checkout can be selected with:

```sh
make UZEBOX_ROOT=/absolute/path/to/uzebox-master UZENET_ROOT=/absolute/path/to/uzenet-master
```

The release pins its tested UART client and boot sources under `vendor/uzenet`,
including the portable C reference and AVR assembly. This keeps the cartridge
reproducible while shared firmware continues to develop. Host transport tests use the matching
pinned transport references and fixtures. Requires the sibling `uzebox-master` checkout,
AVR GCC/binutils, the checkout's `bin/packrom` with `dependency=`
support, a C compiler and Python 3. The normal cartridge is
**`default/WarLords.uze`**. Copy only that file to the SD card. Its asset capsule
is concatenated after a 512-byte header and padded 60 KiB program image; no
separate `GAMEDATA.DAT` or other runtime data file is needed.

After editing the artwork in `resources/`, `make -C default assets` regenerates
the three graphics includes with the checkout's `gconvert` tool.

The build checks flash and static SRAM limits. Original graphics are linked
in flash; fort damage takes a 19-byte mask. Physics never depends on the
sprite compositor's temporary VRAM changes. Video callbacks update changed
bricks and lords instead of rebuilding the entire field every interrupt.

The original wave/noise effects are retained. Linking preserves the kernel's
cycle-counted CALL/JMP instructions: global linker relaxation would shorten
its sync pulses and video lines. The build uses the stock kernel without
requiring the old kernel-patch scripts.

## Verification

`make check` runs the production core with AddressSanitizer and
UndefinedBehaviorSanitizer. It checks both arenas, all four shield paths and reflections,
brick damage, all 16 lord artwork quadrants, skulls, eliminations, revenge
balls, winner accounting, rematches, disabled seats, fractional movement,
clock wrap, pacing and SNES mouse decoding. Twelve seeded four-bot rounds per arena must
finish with valid ball positions and speed limits. Ownership, late-save reachability,
concurrent damage, terminal checkpoints, UART framing and actual custom-firmware
transport regressions also run under the sanitizers. Their results are saved in
`default/tests/cpu-reference-neo.json` and
`default/tests/cpu-reference-classic.json`.

A CUzeBox build with the local debug API, STACK_PROBE, and PACKET_INPUT support
can run the cartridge acceptance test:

```sh
python3 tests/check_emulator.py --emulator /absolute/path/to/test-cuzebox --arena classic
```

This operates the real menus, mixes joypad and physical 32-bit mouse packets,
checks that mouse motion does not accumulate, runs a four-bot match in the
AVR, compares its winner and exact tick with the host reference, checks stack
headroom and missed fields, measures sync, and captures gameplay screenshots.
Python Pillow is required for screenshot export. `tools/build_test_emulator.py`
can create a private test emulator from a compatible CUzeBox source tree.
It also checks simultaneous brick removals, a 240-field four-ball workload,
rematches and returning to setup. These are emulated checks; physical boards
and mice still need acceptance.

## Project status

This build includes local play and four-player UzeNet with per-ball trajectory
authority and monotonic fort damage. Online mode needs the compatible custom
firmware, SPI RAM and SD card. Physical multiplayer acceptance remains pending.
The maintained source uses the stock Mode 3 kernel; collision logic is in
`Game.c`. Local backup archives and emulator settings are excluded from this
repository release.

Four-cartridge network tests require the debug emulator's `NET_PROBE PEER` support:

```sh
python3 tests/check_four_emulators.py --emulator /path/to/test-cuzebox \
  --firmware vendor/uzenet/custom-firmware \
  --arena classic --case soak --frames 500 --delay 120 --jitter 120 --loss 10
```

Use `--case close` or `--case far` with `--target 0` through `3` for the
protected-save and unreachable-save fixtures. Reports record the tested ROM hash
and explicitly identify the established-UART/local-carrier test boundary.

Repeat the emulator checks with `--arena neo` for the other arena.
