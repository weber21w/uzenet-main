# Pass 18 - per-scanline exact-row renderer fix

Pass 17 proved that the full-detail `data/resources/png/bg.png` row dictionary
fits in the ROM/SPI budget, but hardware exposed a renderer-addressing bug. The
picture was recognizable yet each 8-pixel tile column became a set of vertical
color bands. Pass 17 selected a 16-bit flash row pointer only at the beginning
of each <=8-line display-list run, so the first source row of that run was
reused vertically instead of selecting a new deduplicated row every scanline.

Pass 18 keeps the 240x160 arena + 240x8 HUD and the four-rabbit compositor from
Pass 16. It fixes only the exact-background addressing path.

## Exact background representation

`tools/build_assets.py` converts `data/resources/png/bg.png` to RGB332 and
verifies pixel-for-pixel reconstruction. The arena contains 820 unique 8x8
logical tiles but only 2,821 unique 8-pixel rows once the one-row HUD is
included.

Flash stores:

- 22,568 bytes of unique 8-pixel RGB332 rows;
- a 10-bit packed 44x33 logical tile map (1,815 bytes);
- eight 12-bit row IDs per logical tile (10,020 bytes).

At startup those compact descriptors expand to the existing scanline-major
16-bit SPI pointer VRAM. The pointer VRAM is 44 cells * 264 source scanlines *
2 bytes = 23,232 bytes. The exact raw RGB332 source cache used by sprite
background restoration remains in SPI RAM as well.

## Per-scanline SPI stream address

A display-list hot descriptor still covers at most eight scanlines. Its SPI
address is now treated only as the address of the first scanline in that run.
For every visible line the assembly renderer computes:

    run_spi_address + lineWithinRun * (44 * 2)

or an 88-byte stride. The row-pointer image remains entirely in SPI bank 0, so
this adjustment cannot cross the 64-KiB bank boundary in Jump'n'Bump.

This fixes the central Pass-17 mistake: tile IDs may remain constant for eight
scanlines, but deduplicated *row pointers* cannot.

## Left-edge pointers

Fine-X scrolling needs the first two source rows before the sequential SPI
pipeline has produced them. Pass 18 therefore prepares a small cache before
VSync:

    m18_exact_edge_ptrs[168][2]

Each entry is the absolute flash address of the correct unique 8-pixel row for
that visible scanline. The cache is filled from the packed flash-only logical
map/row descriptors while the previous active field is running; it performs no
SPI access and does not touch live raster state.

The active raster indexes this cache by the current visible scanline. RAM-tile
overrides for rabbits continue to use the existing hot descriptor and add the
current 0..7 pixel-row offset in the raster.

## Timing

The per-scanline 88-byte address adjustment is hidden inside the existing SPI
command/address transfer windows. Selecting RAM versus ROM for the two
left-edge cells adds a fixed 14 clocks before first pixel; the same 14 clocks
are removed from the post-render blanking wait. The six-clock pixel cadence and
HSync-to-HSync line length therefore remain unchanged.

The 168-line raster, sparse-column compositor, 16-bit mask-row cache, 36 RAM
tiles, fixed HUD split, and foreground overrun guard are otherwise unchanged.

## Validation

`make validate` now models every camera-Y phase from 0 through 96 and every
<=8-line raster run, verifying that each scanline advances to its own source
row rather than reusing the run's first row. It also reconstructs the complete
RGB332 `bg.png` from the packed logical-tile/row metadata and checks it pixel for
pixel.

A final AVR-GCC link is still required on the normal Uzebox toolchain for the
authoritative flash/SRAM totals and linked-cycle checks.
