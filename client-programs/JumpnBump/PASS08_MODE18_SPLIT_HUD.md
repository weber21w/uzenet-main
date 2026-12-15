# Pass 08 - Mode 18 scrolling arena + fixed horizontal HUD

This pass begins the video migration from Mode 3 to the SPI-VRAM Mode 18 path.
The risky 16-bit/row-dictionary raster is deliberately **not** enabled yet: the
first hardware target keeps the already-known 192-tile compact background so
we can validate smooth scrolling, split-screen timing and four-rabbit sprite
composition independently.

## Raster layout

- Total Mode-18 raster: **240x192**.
- Arena section: scanlines **0..175** = **240x176**.
- Fixed HUD: scanlines **176..191** = **240x16**.
- Arena camera range over the original 352x256 playfield: **X 0..112**, **Y 0..80**.
- The HUD lives in two map rows appended immediately after the 44x32 arena map.
  The combined SPI map is therefore **44x34** tiles. A display-list camera split
  at line 176 switches from the scrolling arena to `(0,256)` for the HUD.
- View masks hide all rabbit sprites in the HUD section.

Putting the HUD at the bottom is intentional for the first pass: arena sprite Y
coordinates remain ordinary screen-space `world_y-camera_y`, with no HUD offset.
The HUD can be moved to the top later without changing the map representation.

## HUD

The first HUD is intentionally minimal: four color/identity markers and a
2-digit bump score for each rabbit. Only changed scores are written back to SPI
RAM. The visible strip uses the first 30 columns of the appended 44-wide rows.

## Rabbits

The four old Mode-3 2x2 metasprites are replaced by four generic Mode-18 16x16
sprite descriptors. `tools/build_assets.py` generates 36 contiguous 16x16
frames plus 1-bit masks, and Mode 18 performs source-image X flipping. Fine
scroll can make a 16x16 rabbit touch 3x3 background tiles, so the established
36-RAM-tile pool still covers the four-rabbit disjoint worst case.

The recovered sprite sheet uses bright magenta key pixels in addition to true
alpha. The Mode-18 mask generator removes both RGB332 magenta key values so the
new compositor does not draw pink boxes around rabbits.

## Exact-background work already generated

`data/mode18_exact_bg.inc` is generated but not linked yet. It is the lossless
RGB332 representation for the next renderer pass:

- 44x32 / 1,408 map cells.
- **820** unique 8x8 graphics tiles.
- Those tiles reduce to **2,807** unique 8-pixel rows.
- Row pixels: **22,456 bytes**.
- 8 row indices per tile, 16-bit each: **13,120 bytes**.
- Exact graphics payload: **35,576 bytes**.
- Future 16-bit VRAM map: **2,816 bytes**.

`tests/validate_mode18_assets.py` reconstructs every playfield pixel through the
map -> tile -> row dictionary and checks it against `bg.png` after RGB332
conversion.

## Builds

The default build is now the Mode-18 video-first target:

    cd default
    make clean && make

The previous Mode-3/audio build remains available as:

    make legacy-mode3

Pass 08 intentionally leaves stock music/SFX disabled in the Mode-18 target.
This keeps the first hardware test focused on raster/split/SPI-VRAM behavior.
The legacy Mode-3 target retains the existing sound path.

Host-side validation:

    cd default
    make validate

This runs the original gameplay/network tests, a new Mode-18 split/HUD/sprite
smoke test, exact row-dictionary reconstruction, and a host compile of the
foreground Mode-18 C core.
