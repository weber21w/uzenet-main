# KittyBros

KittyBros is an Uzebox adaptation targeting the original NTSC NES/Famicom
Mario Bros. gameplay. Up to four cats defend Midnight Alley against rats, dogs, and
hopping rabbits. The C gameplay implementation is written for Uzebox, using
the supplied disassembly as a behavioral reference. No Nintendo assembly,
graphics, or audio is included in the build.

## Play

Load `default/KittyBros.uze` in an Uzebox emulator or on the console's SD bootloader.
The padded `.uze` includes its concatenated asset payload; it is the only file
needed on the SD card.

- Title screen: controller 1 Up/Down or Select chooses one player, two local
  players, UzeLink, or Uzenet. Start begins. UzeLink connects two consoles with
  two pads each. Local play fills the other cats with teammate bots. Uzenet
  asks for 1 or 2 local players, then **BOTS + JOIN** or **4 PLAYERS**.
  BOTS + JOIN opens a roster immediately and lets more machines join during play.
  The roster shows saved Uzenet names, assigned cats and bots. Each machine
  presses Start when ready; late joins show the updated roster before resuming.
  Everyone briefly synchronizes the current world; scores and lives carry over.
  Four-human rooms wait for all declared seats. Load the same ROM everywhere.
- In local one-player mode, controller 2 Start takes over P2. In Uzenet
  BOTS + JOIN, controller 2 can claim an available bot. New machines claim bots
  while existing humans keep their cats. Up to four humans and four machines
  participate; extra admitted machines watch when all cats are already human.
  Takeover preserves lives and score. **C** on the HUD identifies a bot.
- D-pad Left/Right: move. A or B: jump. Start on any participating controller: pause/resume.
- Jump into a platform from below near an enemy. Rats flip after one bump;
  dogs need two. Touch a flipped enemy to kick it away and score.
- Enemies recover and become faster. Bumping an already flipped enemy rights it again.
- Jump into the golden bell in the bottom center to bump grounded enemies.
  Dogs still need two hits; airborne enemies are unaffected. Three uses carry
  between normal phases and refill for bonus rounds.
- Each cat starts with three lives. Death is followed by a temporary platform
  at the top center; move off it to rejoin play.
- Clear all enemies to advance. All players share wave progress and have separate scores.
- The sides wrap around. Enemies leaving the ground level return to the upper entrances.
- Cats can bump and bounce off each other, including through platforms.
- Kicks score 800, 1600, 2400, or 3200 within a 52-frame combo window. Tokens
  released after a defeat and bonus-round coins award 800. The first 20000
  points grants an extra life. Scores have six digits.
- Eligible enemy flips/re-flips award ten bump points. A dog's first anger
  reaction and an empty bump do not award those points.
- A kicked enemy follows a scripted fall through the platforms and splashes
  at the bottom before releasing its token. The last kick freezes normal
  player movement, suppresses remaining tokens, and lets defeat animations
  finish before the phase transition.
- Phases 3, 8, 13, 18, and every fifth phase after that are timed coin rounds.
  Collect all ten for an additional 3000 (first round) or 5000 points per living cat.
- Later phases introduce freezing snow critters; bump them before the 128-frame
  warning ends. Ice makes skidding last longer. Glowing hazards punish lingering
  on one level or bounce around the arena. A platform bump or bell can clear them.

## Build

The Uzenet-enabled build uses the pinned UART v4 client in
`vendor/uzenet`, copied from `weber21w/uzenet-main@68aac37a`. See [UZENET.md](UZENET.md) for module
requirements, controls and protocol/testing limits. SPI RAM is not required.

The normal Uzebox Makefile is in `default/`. With the AVR tools on PATH, run:

```
cd default
make
```

This produces ELF, HEX, UZE, EEPROM, listing and map files in `default/`, then
prints `avr-size -C --mcu=atmega644` with program/data usage and percentages.
`make size`, `make rom` and `make clean` are available. The root Makefile forwards
those commands to `default/` as a convenience. Override `KERNEL_DIR` or `PACKROM`
for another repository layout.

Alternatively, from the project root run `./build.ps1` in PowerShell. It uses the installed Atmel
Studio 7 AVR toolchain and the repository's packrom utility; pass `-AvrBin` to
choose another toolchain directory. Use `-Python` if Python is not on PATH and
`-UzenetFirmware` if the firmware checkout is elsewhere. It compiles directly without MSYS make,
using the same `default/` output layout and AVR size report.
The shared Uzebox kernel is read from `../../kernel`. The project-local Mode 13
scanout/compositor in `kitty_mode13/` uses the shared linker script. Both builders
check its required flash/SRAM addresses before packing the ROM.

The assets in `data/` are not checked in; `make` generates them. To run a test
before building: `python tools/generate_assets.py` and
`python tools/generate_cat_audio.py`.
The script uses the repository's GPL Uzebox tutorial font and generates original
8x16 cat/rat/dog/rabbit/token sprites and alley tiles. The two players are an
orange tabby with a blue collar and a cream kitten with a green collar. Cats
have idle, two running, jumping, skidding and hurt poses; enemies have distinct
walking and overturned poses. Wooden ledges, dim windows, lamps, brickwork,
paw motifs and a large KittyBros sign give the arena an alley theme. All pixel
assets stay in flash, with the same per-actor RAM tile coverage as before.
Sound effects combine original tone sweeps with synthesized cat PCM: a meow
on starting/clearing an alley, a coin chirp, and a hurt yowl. Three signed 8-bit,
8 kHz samples occupy 7203 bytes in flash and use the inline mixer's fifth channel.
No music sequencer or reference sound data is linked. Reproduce the samples with
`tools/generate_cat_audio.py`; preview WAVs are written to `build/cat-audio/`.
A hurt yowl takes priority over coin chirps. Change the pixel patterns to refine the art.

For host gameplay checks: `gcc -std=c99 -Wall -Wextra -Werror tests/game_test.c -o build/game_test.exe`
then run `build/game_test.exe`.
For renderer checks and framebuffer previews:
`gcc -std=c99 -Wall -Wextra -Werror -Itests/render_include tests/render_test.c -o build/render_test.exe`,
then run `build/render_test.exe` and `python tools/render_preview.py` (requires
Pillow). These exercise the production C renderer with a host framebuffer;
the resulting images are previews, not emulator captures.
Run `python tools/reference_check.py` to compare the gameplay constants to
the supplied `disassembly/fc_mb-main` files. The ROM does not require that folder.
`./test.ps1` runs all reference, gameplay, renderer and modeled-UART network
checks; `-Gcc`, `-Python` and `-UzenetFirmware` select host tools/dependencies.

## Fidelity and validation

See [GAMEPLAY_AUDIT.md](GAMEPLAY_AUDIT.md) for the NTSC source comparison,
prioritized gameplay differences, and measured SRAM budget. The build
uses 56 packed RAM tiles, at 32 bytes each, with background repair enabled. Static scenery is
drawn on screen/phase changes; ordinary frames repair sprite cells and update
changing tiles. Direct sprite drawing removes the former 48-byte sprite array.
With networking enabled, static SRAM is 3580 bytes, leaving 516 bytes for
stack/runtime. The inline mixer is frozen under `kitty_mode13` so Make and
PowerShell retain the tested noise-divider behavior with older SDK kernels.
The title has a shaded gold marquee, enlarged cat cameos and pacing rooftop cats, with local/Uzenet choices and Start.

Mode 13, 240x208 pixels, 15 opaque palette colors and a transparent sprite index,
60 Hz fixed-point simulation, up to four cats and four enemy/token actors at once.
Sprite priority alternates even/odd logical slots each video frame to share RAM
tile capacity. A parity-only comparison build draws half the slots per frame
(30 Hz sprite visibility): `./build.ps1 -ParityOnly -OutputDirectory build/parity-only`.
Four-player games automatically use parity-only drawing. All four cats have
controls, collisions, lives, scores, respawns and pause/game-over handling.
UzeLink uses two local pads on each console with a fixed two-frame pipeline;
Uzenet supports one or two humans per machine and mid-game admission through
current firmware's TLS/UDP Room drop-in protocol. See UZENET.md for
wiring, controls, server setup and validation.
The two bottom tile rows are removed, leaving one visible floor row. Eight pixels
are cropped from each horizontal edge; the simulation still wraps at 256 pixels.
The seven original platform segments retain their world coordinates; vertical
coordinates are offset by 16 pixels to fit the Uzebox viewport. The packed sprite
blitter reuses Joust's optimized AVR span code and clips sprites at every edge.
See [kitty_mode13/README.md](kitty_mode13/README.md) for renderer details.
The original 28-sample, 55-pixel player ascent, 21-sample fall
path, hopping ascent, recovery dwell sums, all 11 enemy spawn groups, and combo
points are checked directly against the original NTSC conditional branches.

This is a reference-based playable revision, **not yet a frame-exact replica**.
Jump now reads held A/B, including a held button through landing. Entity contact
wraps across the arena boundary. Player/enemy contact half extents and the
original player/player detection offsets are checked against NTSC actor data;
collision reactions and platform/head geometry still need matching.
Automated checks cover movement, skidding, air momentum, hopping, flips/re-flips,
grounded bell behavior, scoring, extra lives, death/respawn, player collisions,
bonus rounds, freezing, hazards, and long runs across 23 phases.

Remaining differences to resolve through side-by-side emulator tests:

- The characters are 8x16, smaller than the original art. Platform/head physics
  still uses a 16-pixel body height.
- Horizontal acceleration, enemy turning, bump direction/radius, death and
  respawn transitions are simplified state machines; numeric jump samples alone
  do not establish full movement equivalence.
- Four slots are shared by enemies and reward tokens. Original phase 2 can have
  a fifth moving enemy, and the original uses additional dedicated actor slots.
- Kick motion uses the original 25 vertical/horizontal step pairs and the
  viewport-adjusted fall/splash positions. Splash duration, token entrance
  movement and phase transition timing remain adaptations. Floating-score
  animations are absent. Bonus scoring is immediate rather than a tally screen.
- Hazard paths, debut/debounce timing, freeze spread, and collision reactions are
  adaptations. They have not been matched frame-by-frame to the NES routines.
- The later-phase speed progression is approximate. Bonus countdowns use whole
  video seconds and omit the original introductory fraction-of-second delay.
- The source's title demo, instructional interludes, and presentation sequences
  are not reproduced.

Host tests include 36,864 packed-blitter cases covering offsets, both flips,
transparency and clipping, plus pool exhaustion and restoration. A CUzeBox
headless smoke run checks the compiled AVR title and local gameplay; it does not
establish frame-exact NES parity or hardware timing. Uzenet tests model the UART endpoint; live two-console/ESP/relay play
and interrupt-inclusive stack high-water testing are still pending.

The published build 1 foreground-step timing test passed **1004/1004** AVR frames in
CUzeBox: natural two-player input, six actors at all offsets/flips, changing
scores, simultaneous ice/bump/hazards, bonus coins and full arena rebuilds.
The smallest tested spare time before scanout was **0.242 ms**; video timing was
about **60.05 Hz**. This covers local play in the UART-enabled build. See
[GAMEPLAY_AUDIT.md](GAMEPLAY_AUDIT.md#avr-frame-deadlines-2026-10-26) for measured
cases and the reproducible release-ROM test command.

Licensed GPL-3.0-or-later; see LICENSE. The Uzebox font and kernel retain their
original copyright notices and licenses.
