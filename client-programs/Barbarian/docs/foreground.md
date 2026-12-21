# Foreground pillars

The original code redraws `ARBREG` at (0,104) and `ARBRED` at (272,104)
after the fighters and the gnome. Those transparent 48x80 GIF layers are saved
under `reference/amiga-assets/foreground`. Their opaque areas extend continuously
from each outer edge, with a different contour on each stage.

The SPI compositor now clips all four actors and their sword overlays to those
contours. It leaves the existing clean panorama pixels visible over the actors,
so manually edited pillar colors remain intact. The mask moves with the world
through all camera offsets. Simulation, collision coordinates and draw order
between actors are unchanged. Transient blood effects still use their existing
later overlay pass.

`resources/gfx/foreground-{stage}.png` are persistent 214x128 RGBA mask inputs.
Opaque pixels cover actors; transparent pixels expose them. They use exactly
the panorama's horizontal sampling and the original source y=104..183, which
becomes display rows 32..111. Normal builds preserve these editable PNGs.
`tools/build_foreground.py` imports original layers only when an input is absent,
then packs the saved masks. Each row must remain solid from either outer edge;
the left boundary fits x=24..39 and the right boundary fits x=176..191.

The five masks use 400 resident SPI bytes in the sprite/runtime bank. No second
background image, extra draw pass or static SRAM allocation is needed. The
current build reserves 130697/131072 SPI bytes, leaving 375 bytes across gaps;
its application uses 61438/61440 flash bytes and 3580 static SRAM bytes.

The host renderer tests include 600 foreground cases covering all five stages,
camera offsets 0/13/27, both framebuffer histories, facing, sword blood levels,
actor removal, heads and gnomes. Their pixel oracle independently traces the
original GIF transparency. Native scrolling fixtures also place fighters at
both foreground edges and compare actual AVR framebuffer pixels.
