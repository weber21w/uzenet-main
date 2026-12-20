# RCF1 track select

Copy `default/RcProAm.uze` to the SD root as `RCPROAM.UZE`. The displayed game
name and centered title are RCF1. The level preview offers TRACK 01 through
TRACK 07 in order. Left/right selects a level and wraps; A/Start opens car setup and B
returns to setup. Cable and UzeNet hosts supply the authoritative selection.
All consoles must run this build. Single-race selection uses indices 0-6 and
bit 7 for mirroring; bit 6 selects one of three Grand Prix series. The UzeNet
Room profile is RCPROAM4. SELECT toggles mirroring only for single races.

The original `assets/track_source1.png` through `track_source7.png` remain
unchanged. Generated standardized artwork is in `assets/normalized_tracks`.
The converter uses the existing 195 flash tiles: it matches raw pixel patterns
before DAC quantization, standardizes palettes, then chooses material-aware
substitutions for the remaining edge/texture variants. Sources already sharing
the palette retain it. Track 1 is an exact match to the flash atlas. Sources
8-13 are excluded from this catalog.

Every level has a 16 KiB tile map, a 64 KiB physics quad map, a 237-point AI
route, four starting-grid records and preview metadata. Routes and grids are
built from the converted collision map. Finish-strip detection probes both
sides of the strip so layouts with the blue strip above or below the road work.
Track 1 retains its original AI route. Source hashes and substitution counts
are recorded in `assets/track_catalog.json`; validation catches edited sources
that have not yet been regenerated.

The SD trailer contains the padded 60 KiB application, audio, GUI bank, track
catalog, then menu/results graphics. The catalog has fourteen 128 KiB slots and
occupies SPI RAM 0x180000 through 0x33ffff, fitting the 4 MiB module. Each slot
contains the AI route at +0x4000, descriptor at +0x4600, and physics quad map
in its second 64 KiB bank. The boot loader verifies combined graphics/catalog
checksums. The complete SD-ready UZE is 3,293,184 bytes.

With AVR GCC 5.4 the release uses 61,436 / 61,440 application bytes, leaving
4 bytes of flash. Static SRAM leaves 281 bytes for the stack. The extra level
artwork, routes and metadata use SD/SPI RAM. The linker still rejects anything
above the 60 KiB application limit. Timed assembly disables linker relaxation.

Regenerate with Python and `tools/track_requirements.txt` installed:

```
cd default
make assets
make -B
make validate
```

The generator also refreshes the legacy Track 1 map and physics window without
changing its flash tile bank. On WSL, build from this directory with the existing
AVR toolchain. To install the generator's Python dependencies locally, use
`python -m pip install --target tools/track_deps -r tools/track_requirements.txt`.

Validation covers each source revision, every normalized PNG/map pixel, physics
windows, grids/preview metadata, SD packing, all menu/settings/track combinations
within 32 RAM tiles, four real AI drivers on every track at all three difficulties, including mirrored variants,
and cable/UzeNet input replay with Track 07 selected. The emulator check verifies
all seven labeled previews, wrap in both directions, the matching map banks, and
an actual Track 07 countdown and race. Hardware playtesting remains useful for
corner behavior and the visually substituted edge tiles.

For a freshly booted release in CUzeBox with its local API enabled:

```
python tools/test_emulator_boot.py --no-load --timeout 40
python tools/test_emulator_series.py
```

Race entry and restart first tour one complete racing-line lap (237 points,
about four seconds). The countdown banner stays hidden, all cars remain on
the grid, and lap timing starts only after GO. The camera returns to the
local starting grid before the countdown sound begins. Cable/UzeNet tours
advance with shared simulation ticks. The banner reuses the existing track
checkerboard tile, saving 64 flash bytes without changing its pixels.


Mirrored slots use horizontally reflected maps, collision quadrants, routes,
clearance widths and start headings. They reuse the 195 rendered tiles; 75
have exact reflected pixels, and remaining patterns use the nearest shared
artwork. A collision-only entry handles reflected finish strips without adding
flash artwork. The real C AI drivers complete laps on all fourteen variants.

CAR SETUP spends earned points before every round. Upgrade costs are 2/4/6/8,
while championship totals stay intact. START locks your setup and waits for
other human drivers. The final GP screen ranks cumulative totals, breaking
ties by car index. See the README for the three prescribed series.


Whole-course previews use 128x128 silhouettes of the SD racing route, encoded
with sixteen reusable quadrant patterns plus labels and a red starting-grid
marker. Each track slot stores a 2048-byte atlas at +0x4800 and an 800-byte
layout at +0x5000. This needs no bitmap scanline mode or additional flash
artwork. Run tools/build_track_overviews.py when changing catalog routes.

The permanent one-row race HUD shows position, lap and internal speed units.
Lap notices keep the same split and briefly replace the statistics. The game
loads at most four new GUI tiles each frame to protect sprite preparation
(the six-letter FINISH label loads completely before freezing)
while music and effects play. START opens RESUME/RESTART/QUIT; sprite rendering
and the race clock stop while the menu is visible. Network events pause the
shared simulation, so all consoles retain identical state.
