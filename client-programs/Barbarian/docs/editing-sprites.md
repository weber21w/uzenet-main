# Editing sprite pixels

The production sprites are editable PNGs in `resources/gfx`. Common Barbarian
poses include `stand.png`, `idle1.png` through `idle3.png`, `walk1.png` through
`walk3.png`, and `victory1.png` through `victory3.png`. Each animation frame is
a separate file. Both fighters share these images; opponent colors are applied
by the renderer.

Keep each image's existing canvas dimensions and pixel colors. The usual
fighter colors are black `#000000`, skin `#FFB691`, gray clothing `#484848`,
and the magenta transparency key `#FF00DA`. Preserve the existing transparency
key pixels and avoid antialiasing or adding new colors: poses have three
opaque palette entries. Normal `tools/build_sfa.py` builds pack the PNGs
directly and preserve edits. Explicitly running `tools/rip_amiga.py` reimports
the original artwork and overwrites production PNGs.

Sword steel and blood are overlaid using `tools/blade_masks.py`. Body and face
pixel edits need only the PNG. Moving a blade or hilt also requires updating
that pose's sword coordinates there.

For the current local test build, a fresh controller-1 Y press during offline
play starts a fresh solo final-boss encounter using the original campaign
transition. B is the normal offline action button while this shortcut is
enabled. Menu and online controls retain their existing behavior. This is a
temporary testing shortcut, not a decapitation cheat.

The original Amiga boss is at xB=8 on the left, with the hero entering from
xA=36 on the right. The original `xA < 29` fireball damage gate intentionally
remains, so the far-right edge is safe. See
`reference/amiga-remake/barbarian.c` lines 762 and 846, and the port's
`barbarian_ending.inc`.

The shortcut helper and a few existing tiny audio/video entry points use the
unused program-memory gap before the mixer's aligned tables. The three empty
video hooks share one return instruction. The local build still fits at
61,438 bytes flash, 3,601 bytes static SRAM and 131,029 bytes reserved SPI RAM.
