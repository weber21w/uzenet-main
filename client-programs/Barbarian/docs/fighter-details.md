# Muscle definition and the chest blade

The earlier four-pose illustration was a preview. The local art pass now
applies 536 connected crease pixels across all 53 fighter body poses, including
walks, attacks, jumps, reactions, rolls, victories and corpses. Detached heads,
the gnome, Drax and Marianna are unchanged.

The strokes use existing black ink. Using the clothing gray for muscle shading
would tint the lines with the opponent's shirt palette. Faces, equipment,
silhouettes, canvas dimensions and the three opaque sprite colors are preserved.
The creases are baked into the existing packed 2bpp pixels; they add no sprite
pixel bytes, drawing operations or additional palette entries.

`resources/fighter-details.json` contains the pose-specific stroke anchors and
protected face rectangles. `tools/apply_fighter_details.py` previews the traced
versions; `--apply` regenerates the fighter PNGs from the saved flat references
in `reference/flat-fighters`. It records the exact pixel edits in
`data/fighter-details.json`. Normal builds simply pack the saved PNGs, preserving
manual edits. A deliberate Amiga re-rip resets those PNGs; reapply the detail
pass afterwards if desired.

The standing sword mask previously stopped above the chest. Seventeen explicitly
traced gray weapon pixels now cover the chest blade, guard and exposed grip,
also covering the shared
upper-body artwork in idle1 and all three walking poses. The surrounding tunic
pixels stay in the clothing palette. Fingers and black outlines remain intact.
This adds 105 bytes to the pose bank while
leaving application flash and static SRAM sizes unchanged.

`tests/check_fighter_details.py` checks exact source-to-result edits, connected
strokes, face protection, silhouette/color preservation, chest-blade coverage
and separation of muscle ink from steel pixels. The existing renderer and blade
tests compare every packed pose, palette, facing, clipping and blood stage
against independent coordinate/pixel oracles. The before/after runtime preview
is made by `tools/preview_runtime_details.py` from the actual packed banks.
