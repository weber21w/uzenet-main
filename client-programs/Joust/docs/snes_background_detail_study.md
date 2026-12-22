# SNES background detail study

Preview-only follow-up to local build 55. The current title, font, approved
birds, gameplay palette, ROM and shipping graphics are unchanged. ROM SHA256:
87a18542f7e059a32a62b9bb910e9475b27b8dd6a5a3ddf346452a013398cc59.

The captured SNES upper-middle rock ledge contains five nonblack rock colors:
(74,32,0), (148,72,0), (255,105,0), (180,105,74), (148,149,148).
Current 7800-derived scenery uses four nonblack palette slots: 2,5,7,9.
This observation is about sampled rock artwork, not the full game's color limit.
SNES fine contour lines and differentiated facets are the useful transfer.

Both studies preserve every original native opaque pixel and hole and use the
unchanged fifteen-color gameplay palette. The SNES shades map to current dark
shadow, olive, gold, existing light olive, and gray. Slot 14 supplies the fifth
rock ink, without a new palette slot or sacrificing any bird colors.
A adds selective light-olive accents to original olive pixels using source
facets and neighboring highlights; caps and dark cracks retain their pixels.
B transfers all valid sampled source rock colors within the original silhouettes.
Samples containing actors, text, black gaps or other colors leave old pixels.
Platforms and the base are sampled independently at their existing dimensions.
These are static native-grid mockups with identical approved birds, representative
HUD text and original lava. They are not emulator captures of a modified ROM.

Artifacts: default/native/snes-background-previews/scene-options.png,
detail-options.png, current-scene.png, subtle-scene.png, transferred-scene.png,
and report.json. Regenerate with tools/preview_snes_backgrounds.py, which requires
the existing joust-play300.png reference capture. Normal builds do not use this
study or require a SNES ROM/core. Title source files are not touched.

Both static candidates add nine distinct 8x8 scenery tiles: 68 -> 77 (+288 raw
bytes). These are static-view counts excluding font/lava/patched scenery and are
not final linked-size estimates. Build 55 has 844 application flash bytes free
and 112 of 128 native flash background tile slots occupied. Full bridge/spawn
variants, deduplication and linker alignment must be built before claiming fit.
No additional destination sprite RAM tiles are inherently needed when background
cell coverage is unchanged; changed patterns must also be checked against the
native background patch recipes and all variants. No timing claim is made.

Recommendation: preserve the current ledge caps and overall olive/gold identity;
use selective facets on ledges, with the richer base treatment where it remains
readable around the black score band. The source lava in these sampled SNES
frames is largely flat red, so it offers little extra texture to transfer.
