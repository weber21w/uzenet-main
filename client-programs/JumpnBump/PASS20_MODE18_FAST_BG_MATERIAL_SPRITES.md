# Pass 20 - restore fast exact background; shared-material rabbit sprites

Pass 19 proved that vertically delta-compressing the row-VRAM metadata in flash
was the wrong place to recover ROM.  Although the cold decoder reconstructed the
reference stream, the per-frame edge decoder walked all 264 source lines x 16
columns and destroyed the foreground timing margin.  On hardware it also
exposed corruption at the fine-X left edge and in sprite-restored cells.

Pass 20 therefore starts from the Pass-18 exact-row renderer again:

- 820 exact RGB332 source tiles remain represented by 2,821 unique 8-pixel rows.
- The 10-bit logical tile map and 12-bit tile-to-row metadata are restored.
- `jnb_prepare_exact_edge_ptrs()` is again direct random access over only the
  168 visible lines; there is no compressed stream walk in the frame loop.
- The per-scanline 88-byte row-pointer SPI stride from Pass 18 is unchanged.
- The 240x160 arena + 8-line HUD and four-rabbit Pass-16 compositor remain.

## Flash recovery moved to the rabbits

The four rabbit color banks have identical masks and corresponding pixels form
only ten distinct four-color material tuples.  Instead of 36 independent
full-color 16x16 frames, the Mode-18 asset generator now emits:

- nine shared 16x16 material-ID frames: 2,304 bytes;
- nine shared 1-bit mask frames: 288 bytes;
- four 16-entry exact RGB332 material palettes: 64 bytes.

The previous Mode-18 rabbit payload was 9,216 pixel bytes + 1,152 mask bytes =
10,368 bytes.  The new payload is 2,656 bytes, saving 7,712 bytes before the
small compositor support code.

The four palettes are copied to 64 bytes of SRAM once during Mode-18 startup.
The hot compositor therefore performs its existing PROGMEM pixel/material read
plus one SRAM palette lookup for each opaque sprite pixel.  Geometry, masks,
flips, animation frame selection and final RGB332 pixels are unchanged.

`tests/validate_mode18_pass20.py` reconstructs all 36 original player frames
pixel-for-pixel from the generated material frames and palettes.  The complete
`make validate` suite passes.
