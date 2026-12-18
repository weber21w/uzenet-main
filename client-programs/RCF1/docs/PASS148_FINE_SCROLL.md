# Pass 148 — one-pixel X/Y scrolling

Hardware baseline: pass147 coarse scalar-camera scrolling works on Uzebox.

Pass148 retains the stock VSYNC mixer, the 240x224 six-cycle direct-color
raster and the sequential SPI-RAM map stream, but changes D-pad motion from
8-pixel tile steps to one source pixel per frame.

## Horizontal fine scroll

The renderer uses one timing-unified encoding:

- actual fine X 1..7 is encoded unchanged;
- actual fine X 0 is encoded as 8.

The source raster is always

`(8-f) pixels of tile0 + 29 full tiles + f pixels of tile30 = 240 pixels`.

Encoding aligned X as `f=8` eliminates a separate aligned hot path. In that
phase logical tile1 is mapped to the real first source tile, so the zero-pixel
logical tile0 prefix is harmless.

The first two source-tile edge pixels and row pointers are staged in the
existing `rcproam_vm_edge_pixels` / `rcproam_vm_hot_rows` storage during
VBlank. The SPI transaction begins at logical tile2. Tiles 2..30 are still
read directly and sequentially from SPI RAM while the raster is active.

## Vertical fine scroll

Each scanline computes `source_y = visible_line + fine_y`. `source_y>>3`
selects the SPI map row and compact pointer-cache row; `source_y&7` selects
the 8-byte flash pixel row. Edge-cache indexing uses a full 16-bit
`source_y*2`, covering all 232 cached source scanlines.

## Timing

The pass147 21-cycle map-address setup remains 21 cycles. After launching the
first sequential data byte, pass148 uses a 48-cycle cache/pointer setup,
exactly replacing pass147's `WAIT17 + IN + OUT + 29-cycle` setup. The fine
renderer retains the same 17-cycle entry phase, 240*6 raster clocks, and
8-cycle close/blank/RET epilogue. The existing post-render wait remains 33
cycles.

No ADPCM4, RAM-tile overlay, or real R.C. Pro-Am graphics are enabled yet.
