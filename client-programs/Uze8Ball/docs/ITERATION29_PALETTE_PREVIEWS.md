# Iteration 29: exact Mode 13 palette and source previews

This pass replaces the earlier concept-only color treatment with an exact
15-entry Mode 13 extended palette. The palette is stored in one shared source
file (`mode13_palette.c`) so the AVR renderer and host preview use the same
BBGGGRRR bytes.

## Palette roles

- 0: black / pockets / 8-ball shade
- 1: dark blue-grey HUD background
- 2-3: felt base and texture green
- 4: pale-cyan guide and meter accent
- 5-7: dark, medium, and highlighted wood rail colors
- 8: white text, cue ball, and stripe caps
- 9-14: yellow, blue, red, purple, orange, and green ball colors

All 15 entries are unique. Sprite nibble 15 remains transparent and is not part
of the installed palette.

## Table art

The rail tiles now join continuously across tile boundaries instead of looking
like a row of isolated beads. Separate horizontal and vertical marker tiles add
white table diamonds at selected positions for 64 bytes of ROM tile data.

## Debug HUD

Renderer RAM/skip counters are no longer shown in normal builds. Use:

```sh
make debughud
```

to restore them for RAM-tile pressure testing.

## Palette-accurate previews

Run:

```sh
python3 tools/render_mode13_previews.py
```

The script compiles the actual game sources against the host stub, drives the
title/aim/English states, and renders:

- `docs/previews/title_actual_mode13.png`
- `docs/previews/aim_actual_mode13.png`
- `docs/previews/english_actual_mode13.png`
- `docs/previews/palette_actual_mode13.png`

The previews use the real VRAM, `PoolTableTiles`, four ROM sprite banks, sprite
descriptors, and exact BBGGGRRR palette. They are host renders rather than
Cuzebox captures, but they do not invent colors or artwork.
