# Iteration 31: supplied pocket-art integration

The six pocket openings now match the palette-accurate reference supplied during development.
The reference was already a nearest-neighbor 4x rendering of the game's 192x96 table region and
used only colors from `PoolMode13Palette`.

Changes are deliberately limited to 52 native pixels:

- Corner-pocket inner jaw transitions no longer protrude into the felt.
- Top and bottom side pockets have a clearer leather lip at the table edge.
- The dark well, blue-grey liner, wood rails, palette, tile count and table geometry are unchanged.

`tools/verify_pocket_art.py` compares all six pocket regions in the generated source preview to
`docs/previews/pockets_user_reference_native.png`.
