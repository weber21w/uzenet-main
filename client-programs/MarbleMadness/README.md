# Marble Madness campaign development

[Download the campaign preview](https://uzenet.us/downloads/marble-madness-campaign-preview-20261216/MarbleMadness.uze) or use
[release/MarbleMadness.uze](release/MarbleMadness.uze). Only that UZE goes on the SD card.

Two real emulated controllers completed Practice (3,875 updates) and Silly
(1,262 updates, no deaths), then advanced naturally into Beginner and Ultimate.
Neither run missed a frame or overflowed the RAM tiles. All six openings,
course-transition fixtures, held-chord and damaged-image checks passed.
Qualification is scoped in [validation.json](validation.json); a complete
natural six-course race has not been qualified.

![Practice start](screenshots/practice.png)

This development version connects six course starts and results-to-next-course
progression for two local players. It starts at Practice. It is not a completed
game: actor types 10, 16 and 41 and their children still require implementation;
additional Silly NPC/particle presentation, sound and online play are unfinished.
Physical hardware has not been qualified.

The display remains 224 by 192, with 39 composite RAM tiles. Each course uses
its own flash artwork and application image. The resident Bootloader 5 changes
images between races; expect its programming screen during that pause. Image
checksums are validated before the request. Scores, time, player survival and
native RNG state cross the load in a checked SPI RAM handoff. Practice keeps static
rail pixels in flash and reapplies them over marbles behind the railings.

## Build and install

Install Python 3.10+, AVR GCC/binutils, avr-libc, a host C++ compiler and Make.
The generated course artwork is included: an SDK checkout, original NES ROM,
Python packages and a network connection are not needed for a build.

```
make verify
```

Copy **only `build/MarbleMadness.uze`** to the SD-card root, retaining that
filename. This padded UZE contains all six application images and the complete
asset payload through packrom's `dependency=` support. The intermediate DAT
files and course images are build products, not additional SD installation files.
Requires Bootloader 5.0.06 or later, 128 KiB SPI RAM and two controllers.

## Controls

- Each player's D-pad rolls its marble; A boosts.
- Player one's Start pauses or resumes during a race.
- On results, release and press Start to continue if someone finished.
- After Ultimate, or when both players time out, Start begins a fresh Practice
  campaign. A timed-out player stays out of subsequent courses until that reset.
- Start+Select begins a fresh campaign.
- For development, hold Start+Select with Left/Right/Up/Down/A/B to start
  Practice/Beginner/Intermediate/Aerial/Silly/Ultimate respectively, without carry.

## Validation scope

The development workspace retains per-ROM emulator reports. Opening checks,
terminal-state transition fixtures and naturally completed races are distinct
claims. See the workspace campaign progress report for the current evidence.
The earlier course-4 race ROM is preserved in [release/course4-20261216](release/course4-20261216). Its exact standalone source is available at [commit 908b8597](https://github.com/weber21w/uzenet-main/tree/908b8597eb7b4c7276f18b58b529c652e00d5167/client-programs/MarbleMadness).
