# Pass 222 — assembly palette compositor (no dropped frames)

Goal: free foreground time for a game engine. Pass 221 dropped 62 of 600
frames with 4 cars scrolling; the C compositor used ~84k of the ~97k cycles
available to foreground code each frame.

## What changed

* `rcproam_car_blit.s` (new), modeled on Mode 3's `BlitSpritePart`:
  * `RcpBlitCar4` blits a whole 16x16 car from the existing packed 4bpp frames
    (`rcproam_car_frame_pixels`, 128 B/frame). Index 0 is transparent; other
    indices go through a 16-byte palette buffer, so all car colours share one
    frame set. X/Y flip come from `car_orientation_flags` (all 64
    orientations). Rows are walked across up to 3 RAM-tile columns with
    per-tile-row destination pointers and constant source steps.
  * `RcpCopyTile64`: unrolled LPM/ST background fill (5 clocks/byte).
* SRAM alignment (Makefile `--section-start`):
  `rcproam_vm_ram_tiles` 0x0100-0x09FF, `rcproam_car_palette` 0x0A00,
  `.data/.bss` from 0x0A10. Palette lookup is `YL=index`; a tile row never
  crosses a page, so the destination step is `INC XL`.
* `car_sprites_8bpp.o` is no longer linked (flash 57.3K -> 55.2K text).
* The demo gives each car its own palette and spins it through all 64
  orientations.
* `make size` now also prints the aligned sections: `avr-size -C` "Data"
  does not include them (add 2,320 bytes).
* `validate_pass222_asm_compositor.py` replaces the obsolete pass211 check.

## Measured (cuzebox, 600 frames, 4 cars, diagonal scroll)

| | Pass 221 | Pass 222 |
|---|---|---|
| Foreground work / frame | ~90k | ~56k |
| Spare (waiting for VSYNC) | ~14k | ~47k |
| Dropped frames | 62 / 600 | 0 / 600 |

Foreground breakdown now: RcpBlitCar4 16.4k, RcpCopyTile64 11.5k,
ProcessSpritesCustom (allocation) 7.7k, BuildEdgePixels 7.1k, BuildHotRows
4.3k, RamTileStream 2.7k, init backgrounds 1.9k, find_ram_cell 1.7k.

Verification: every car in 414 sampled frames matches a reference render
pixel-for-pixel (all 64 orientations, all 8 fine-X and fine-Y phases, 4
palettes); HSync/VSYNC stay exact; music stays bit-identical to the reference
decoder.

## Next headroom (not done)

* Skip fully transparent car rows via the existing masks (~2k).
* Unroll the fixed 8-pixel middle segment (~2-3k).
* Rebuild edge pixels only for rows whose tile0 changed (~5k).
