# Original Amiga graphics pass

The development build 2 artwork mixed resized/cropped sprite images with
192x120 backgrounds. The renderer then compressed the fighters horizontally
again. The cropped poses did not retain the original common foot anchor.

The source assets were recovered from the user's supplied
Desktop/barbarians/barbarianAMIGA/AMIGA directory. Selected originals are now
preserved under reference/amiga-assets, with hashes in data/amiga-graphics.json.
They belong to the supplied 2012 Amiga remake by FL, credited in the original
source; they are not newly drawn artwork.

`tools/rip_amiga.py` recreates 79 graphics images from those originals: 72 sprites
and seven stage/menu/title images, plus the separately adapted ending text.
Gameplay now crops the source to (40,72)..(280,200),
removing the logo/HUD area and decorative side frame. The 240x128 action area
maps to a 160x128 display: x'=2(x-40)/3, y'=y-72. Title/menu images retain
their whole source frame and map to 160x128 separately.

Nearest sample selection preserves all 53 original full-height fighter canvases
as 80 rows. A normal 40x80 canvas becomes 27x80 pixels, compared with 20x48 in
build 3. The standing anchor is row 32 and the feet reach row 111. The canonical
game bounds are unchanged, so fighters can enter and exit through the cropped
edges. Sprite canvases are not trimmed.

The four unused legacy life/shadow frames remain in the logical directory for
ID compatibility; they are not submitted by the current fighter renderer.
The renderer uses native display pixels with no further horizontal resampling.
Wide mirrored attacks retain the original leftward canvas extension; opponents
face each other. Canonical gameplay coordinates, collision rules and tick
timing are unchanged.

The cropped stage no longer includes the baked logo/life indicators. Later
work adds the opaque dynamic HUD, blood effects and the scrolling panorama.
[Foreground pillar occlusion](foreground.md) now follows the original layers.
Complete natural match progression still needs source comparison.

Boot shows the original title/high-score image and services music while it
waits for input. A button enters single-player play; START+SELECT can also
enter the normal UzeNet join path. The later [frontend](menus-and-motion.md)
adds explicit mode selection, controls and connection menus.

Reproduce without access to Desktop:

```sh
python3 tools/rip_amiga.py
python3 tools/build_sfa.py
python3 tests/check_amiga_graphics.py
python3 tests/check_scaling.py
```

The original import can be repeated with `--source PATH/AMIGA`. The build
recomputes the music archive offset after graphics sizes change. The fresh
sprite bank is 20,926 bytes and the largest cached pose is 457 bytes. The build
generates and checks its SPI layout; the full bank fits below the fixed ADPCM
bank. Both framebuffer copies and the clean background are 10,240 bytes each.
The 8 KiB music ring remains intact, with 18,577 bytes unreserved in 128 KiB SPI.

The compositor now blends two pixels per operation using a 128-byte palette/mask
lookup and a tested AVR row kernel. An unused 256-byte raster scratch allocation was removed; the raster
cycle count is unchanged. Audio producers refill useful batches rather than a
one-byte vacancy, retaining roughly 17 ms of queued audio at the refill threshold.
The main loop also consumes pending video-field time immediately after a draw,
instead of always waiting for another field before it can catch up.

Actual AVR screenshots are saved in build/startup-check/title.png,
gameplay.png and combat.png. Timing and individual-field cadence are reported
by tests/check_startup.py --performance --cadence. The test also checks a stack
watermark across SD, audio, rendering and gameplay calls. Changed-image counts
reflect the original pose cadence, not gameplay update rate. Physical hardware
and browser performance are not established by native emulator checks.

The final cropped-view run records 501 updates in 600 video fields (50.1 Hz),
zero raster deadline misses and zero music/effect underruns. The 120-field
cadence sample records 100 updates with at most two consecutive idle fields
and a maximum three-update catch-up burst. Sixty-eight AVR gameplay/camera
fixtures pass. The stack watermark observed 322 bytes used and 358 bytes still
untouched below the stack across this run; this is measured test coverage, not
a worst-case stack proof. The linked blitter passes 2,000 cases / 24,936 pixel
pairs, including both directions, transparency, palette changes and RAM page
crossings, with no SPI access and preserved AVR callee-saved registers.

The gnome and severed head are now rendered after the fighters, matching the
original draw order. The gnome uses y=80 in the cropped view (the original
foreground y=152), with a 32-row canvas ending at display row 111. It is drawn after the fighters. Head coordinates include the
original +7 draw offset, except in the football branch where the original
already supplies pixel coordinates. Head images appear only for decapitation
states 80/81. Numeric poses 32/33 are headbutts, not headless victim poses;
the latter are 51..54. This fixes the accidental headless headbutt animation.

The compositor has four source caches: the existing full fighter caches plus
two 141-byte caches for the smaller actors. Extra actors cost 374 additional
static SRAM bytes, with no additional SPI allocation. Source-span byte counts
share a packed directory with palette IDs; seven shared palettes replace 73
copies, and AVR computes source offsets from byte counts on a pose change.
The host-only flat palette/offset tables remain independent pixel-test oracles.
Stage palettes reserve slots 0,1,2,3,4,8,10,12 for actor colors, including the
gnome greens and Drax purple; remaining slots are selected per background.
Pair blending tables are retained until an actor's pose or flags change.

The duplicated control direction decoding was compacted to fit these actors
within the 60 KiB application limit. `tests/check_controls.py` compares all
128 input masks, 256 facing values and demo/player modes against the preceding
handlers: 393,216 complete-state comparisons, plus 65,536 SNES cardinal masks.
The original mirrored diagonal numbering and preserved AI attack flags remain.
The C compiler disables wide-type splitting to reduce AVR code size; raster
and mixer assembly timing is unchanged.

The actual AVR head/gnome fixtures compare all 10,240 displayed framebuffer
bytes with an independent whole-scene oracle for each of 12 combinations.
`build/startup-check/gnome-head.png` decodes the checked SPI front buffer using
the AVR palette; it is not a source-asset mockup.

## Ending candidate update

The current candidate adds the three original fireball poses and a separately
cleaned boss background: 76 encoded poses and 79 checked source/derived graphics
assets. Ending text uses an independently checked 704-byte bitmap with the
reference Uzebox 8x8 font. The older measurements and cache sizes above describe
build 7; current small caches are 141/56 bytes, and palette slots 5/7 additionally
reserve blue/white for messages and fireballs. All original pose streams remain
unchanged. There are now 16,416 scaling cases and 83 AVR fixtures, including
whole-frame comparisons of boss projectiles and both endings.
See [ending.md](ending.md) for current memory and timing results.

Display-only walking smoothing and its separate before/after measurements are
documented in [walk-smoothing.md](walk-smoothing.md). It does not resample art,
change gameplay cells or replace any original animation frames.
