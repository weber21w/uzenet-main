# Pass 152 - RAM-tile sprite overlay

Baseline: pass151 racetrack render is correct and scrolls at one-pixel X/Y
resolution on hardware.

## Test asset

- `assets/test_sprite.png`: 16x16 RGB source.
- RGB `(255,0,212)` is transparent.
- `tools/build_test_sprite.py` regenerates `test_sprite.c/.h`.
- Opaque pixels are converted to Uzebox `BBGGGRRR`.

## Composition

The test car is screen-space anchored at `(112,104)`. Every camera update runs
during VBlank and:

1. publishes the actual camera/fine-X/fine-Y state;
2. clears the mode's RAM-tile override pool;
3. copies each touched background 8x8 tile from the track tileset into SRAM;
4. overlays only opaque car pixels;
5. builds compact `[gap,ramTile]` transition streams;
6. builds 15-byte hot-row records and edge-pixel caches.

A 16x16 sprite can touch at most nine 8x8 source tiles under arbitrary fine
scrolling. The mode currently reserves 24 RAM tiles.

## Raster

The stock VSYNC mixer remains untouched. The shell uses SPI transfer wait
windows to stage the old ROM/RAM renderer state, then calls
`rcproam_vm_render_scanline_hot`. The renderer retains its six-clock pixel
slots for ROM->ROM, ROM->RAM, RAM->RAM, and RAM->ROM transitions.

Outer Mode23-style frame registers `r20/r21` are saved around the renderer;
`r22/r23/r24` are reconstructed after each scanline. Timing compensation keeps
the pass151 first-pixel phase and HSync cadence.
