# Marble Madness for Uzebox

A local two-player course-4 development preview. Both marbles start on the
native spawn platform, race through the course and transport, and reach GOAL.
Live timers, camera tracking, finish places, final scores and Start retry are
connected. The display is 224 × 192 with 39 composite RAM tiles.

[Download the current preview from uzenet.us](https://uzenet.us/downloads/marble-madness-course4-race-20261216/MarbleMadness.uze),
or use [the packaged ROM in this repository](release/MarbleMadness.uze).

Copy **only `MarbleMadness.uze`** to the SD-card root and retain its filename.
Its complete asset payload is appended using packrom's `dependency=` support.
Requires Bootloader 5.0.06 or later, 128 KiB SPI RAM and two controllers.

![Native course-4 start](screenshots/course4.png)

## Controls

- Each D-pad rolls its marble; hold A to boost.
- Player one's Start pauses/resumes.
- Start+Select restarts the course through the loading screen.
- After both players finish or time out, release and press Start to retry.
- Hold only player one's Select during initial loading for the dense development arena.

This preview boots directly into two-player course 4. Campaign progression,
remaining courses and behaviors, active audio and online play are unfinished.
Physical hardware has not been qualified.

## Build

Install Python 3.10 or later, AVR GCC/binutils, avr-libc, a host C++ compiler
and Make. The recorded release was built with AVR GCC 5.4.0. No external
Uzebox SDK checkout, original NES ROM, Python packages or network connection
is required to build this folder.

```sh
make
```

The output is `build/MarbleMadness.uze`. The builder compiles the bundled
packrom and selected game/kernel sources, then packages and pads the UZE with
its asset dependency. Repeating `make` rebuilds the editable sources.

```sh
make verify-release
```

This rebuilds and checks both the output and `release/MarbleMadness.uze` against
the qualified SHA-256, application CRC/padding and embedded payload. Source
changes can be built normally; they need fresh gameplay/timing qualification
before updating the recorded release and its verification claims.

## Source layout

- `src/`: selected renderer, streamed pose adapter, timers, results, loader integration and silent mixer.
- `simulation/`: motion, terrain, world, actors, RNG and respawn/transport logic.
- `storage/` and `asm/`: single-UZE Bootloader 5 transport, catalog and SPI helpers.
- `kernel/`: required Uzebox kernel sources and Mode 3 raster inputs.
- `assets/`: generated flash artwork, reference binaries, terrain headers and embedded payload.
- `generated/`: required course rules, checkpoints and shared constants.
- `tools/`: standalone builder, cycle-preserving branch protection, packaging verifier and packrom source.
- `release/`: the qualified single UZE, checksum and package manifest.

The builder compiles `assets/assets.c` and `assets/tiles.S`; the `.bin` files
retain the corresponding generated reference data. Build outputs and caches
are ignored by Git. Original source notices are retained; see `LICENSE`.

## Recorded verification

These results apply to SHA-256
`fc8475afc7cee26c8bb8ad4cba04f36177e0f53dc4ad18a6835022db32cd6916`.
The standalone build in this folder reproduces that exact ROM.

| Check | Result |
| --- | --- |
| Complete controller-driven local race | 1,262 updates; blue first, red second; neither player died |
| Canonical state, native sprite records and pixels | Matched each update; selected actual raster captures passed |
| Camera coverage | Y=936 down to 0 |
| Final scores | Blue 7,460; red 2,360 |
| Results and Start retry | Passed with the final snapshot frozen |
| Opening / dense scenes | 600 updates each; zero missed deadlines |
| All 39 RAM tiles | 232-update capacity regression passed |
| Pose expansion / timer rows | 208 / 700 linked cases passed |
| ROM/RAM pixel pipeline | 112 linked cases; six cycles per pixel |
| Minimum measured unused live stack | 128 bytes |

The winning run, opening, timeout and capacity regression used actual emulated
controllers without canonical, camera, SPI, OAM, GPIO or pad-variable injection.
The dense benchmark uses its recorded controller-variable overrides after real
Select-held startup. These checks cover these routes/scenes; they do not
establish every layout or physical hardware. The qualification summary is in
`validation.json`; the packaging verifier is independent of that gameplay run.

Program size is 61,368 bytes, leaving 72 application flash bytes. Static SRAM
is 3,710 bytes. The UZE is 560,640 bytes, including 498,688 embedded asset bytes.

![Controller-driven race results](screenshots/results.png)
