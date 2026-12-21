# Iteration 39 status

This iteration fixes the graphics-ripping direction.

The previous ROM graphics pass emitted raw/page-linear 2bpp preview sheets. Those
page sweeps are not suitable source graphics for Joust, because the original
7800 render path does not store sprites as contiguous 8x8 tiles. MARIA object
rows are effectively addressed by a fixed graphics low byte and descending high
bytes; `AddSpriteToRenderList` also splits tall objects into 8-pixel display-list
zones.

Changes:

- Replaced raw page-preview sheets with named MARIA object-frame sheets.
- Width is now derived from the MARIA palette/width byte: `32 - (value & 0x1f)`.
- Actor rows are decoded using fixed-low / descending-high pointer slicing.
- Added frame sheets for:
  - airborne birds
  - walking birds
  - spawn birds
  - riders
  - eggs
  - pterry
  - troll
  - explosion/dissolve effects
  - static background objects
- Added `decode_diagnostics.png` with normal/X-flipped/Y-flipped/XY-flipped
  samples for checking orientation assumptions.
- Added `assets_png/debug_scaled/*_x4.png` inspection previews. These are only
  for visual checking; the source sheets remain 8-bit indexed 128x128 PNGs
  aligned to 8x8 tiles.

The output is much closer to real object art than the old page sweeps, but the
palette assignment is still provisional. Final Uzebox colors should be chosen
manually after the graphics are packed.
