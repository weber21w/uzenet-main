# Iteration 44: extended-palette background encoding

The emulator corruption was not a palette-selection problem or an HSync
problem. The table/background assets were stored as ordinary low-nibble-first
4bpp bytes, while extended-palette Mode 13 treats every background/RAM-tile
byte as an index into its 256-byte two-pixel palette LUT.

Sprite source banks are different: `BlitSpriteExtended()` expects ordinary
4bpp sprite nibbles and converts the destination RAM tile through
`PaletteExtendedToStandardTable` and `PaletteStandardToExtendedTable`.
Therefore:

- `PoolTableTiles` must use the kernel's extended pair encoding.
- `PoolBallBank0..3` must remain ordinary low/high-nibble 4bpp.
- Host previews must decode background tiles through the inverse extended
  table, but decode sprite banks as ordinary nibbles.

Changes:

- Added `mode13_pair_encoding.h`, generated from the active kernel's
  `PaletteStandardToExtendedTable`.
- `P(left,right)` in `pool_table.c` now emits the correct extended byte.
- Static-rack includes now emit `P(a,b)` expressions instead of raw packed
  bytes, so they receive the same conversion.
- The preview renderer now decodes extended background tiles correctly.
- Added `tools/verify_mode13_background_packing.py`, which compiles both the
  semantic standard version and the encoded version and compares all 2,848
  background bytes.
- Added `make verify-mode13-packing`.

This repair should correct the table/HUD colors and also restore valid
background bytes before `BlitSpriteExtended()` composites ball sprites into
RAM tiles. It does not remove the separate RAM-tile visibility limit: with 16
RAM tiles, an unaligned 8x8 ball can still consume up to four RAM tiles.
