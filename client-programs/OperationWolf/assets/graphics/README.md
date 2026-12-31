# Editable Operation Wolf artwork

Edit **graphics.png**. It is a 1024 × 3820 RGBA PNG at the game's native pixel
sizes, with 241 labeled regions. Keep the canvas size and the region positions.
Use a pencil tool and zoom with nearest-neighbor filtering.

The sheet includes six mission backgrounds plus the shared ambush artwork,
normal/flipped/special sprite sets, title, every presentation bitmap, all 51
HUD tiles, and all 172 intro pictures. `baseline.png` is the original shipped
art in exactly the same layout. `comparison.png` shows selected before/after
examples. `source/` contains higher-resolution references.

## Editing

- Background strips are 512 × 72 logical pixels. The compiler supplies the
  scrolling wrap automatically.
- Each sprite set is 64 × 64. Four 4 × 8 source cells are grouped into each
  8 × 16 editing block, arranged as eight columns and four rows. The game
  assembles cells using its original sprite tables; vehicles and some effects
  span multiple blocks. Keep changes inside the cells. Normal, flipped, and
  special graphics are separate, so retouch corresponding forms together.
- Sprite transparency uses PNG alpha. Paint black with full opacity for a
  solid black outline; erase pixels for transparency. The importer keeps
  those two cases distinct.
- Each stage's background and three sprite sets share 16 palette slots. The
  8 × 8 swatches beside it are editable. Slots 0 and F stay black, 1 stays
  white, and 2 stays yellow for the live cursors and effects. Other slots may
  change. Repaint a whole swatch to recolor its original pixels; newly painted
  colors are mapped to the edited palette. Presentation palettes are separate.
- HUD graphics use their actual 8 × 8 display pixels. Font/life tiles occupy
  the upper grid; the three resource icons are assembled vertically as 8 × 16
  images underneath. Keep the final glyph/icon scanline black because the
  display deliberately skips that line. The compiler checks this.
- The intro uses one shared palette and 172 fixed pictures. Its timing and
  presentation commands are preserved. The compiler rebuilds the two-buffer
  delta stream and rejects edits exceeding its 40 KiB SPI region.

Cursor shapes are generated during scanout, rather than stored in a bitmap.
Collision boxes, enemy scripts, animation selections, health, and ammunition
are game logic; painting the sheet does not alter them.

## Build a playable preview

From the Operation Wolf project directory:

```sh
PYTHONPATH=build/python python3 tools/build.py \
  --graphics assets/graphics \
  --output build/graphics-preview/OPWOLF.UZE
```

Copy only that **OPWOLF.UZE** to the SD card root. All edited artwork is inside
the single padded UZE; PNG files and other runtime data files are unnecessary
on the SD card. The 128 KiB SPI RAM expansion is still required. Both Uzenet
players need the same preview artwork/build.

`--output` preserves `default/OPWOLF.UZE`. Omit `--output` when you want to
replace it. A build without `--graphics` uses the original art plus the approved
native enemy redraws described below. The converter
retains a separate immutable base payload, so repeated preview/original
builds do not accumulate edits.

To validate the image packing:

```sh
PYTHONPATH=build/python python3 tools/check_graphics.py
```

The check verifies an exact byte-for-byte round trip of `baseline.png`,
including sprite transparency, HUD tiles, and the intro stream. It also
checks palette-only recoloring, deterministic import, unchanged presentation
commands, and rejection of reserved-color/canvas-size mistakes.

## Initial cleanup and regeneration

The first pass reconstructs downsampled pixels with Lanczos filtering, uses
a texture-preserving blend on backgrounds, and reduces transparent sprite
blocks independently to prevent adjacent poses bleeding together. Portraits
receive mild sharpening and palette quantization. Native lettering, HUD
icons, and the already-qualified intro are retained initially; they remain
editable. This is a scaling/cleanup pass, not a hand-redrawn replacement set.

Normal builds never overwrite this PNG. `tools/export_graphics.py` creates a
new sheet and refuses to overwrite an existing `graphics.png`. Its explicit
`--replace` switch regenerates the sheet and discards direct PNG edits; keep
your edited copy before using it. `manifest.json` records the packing layout
and original palette indices; keep it alongside the PNG.

## Title chooser

`tools/build_title.py` prepares the 128 × 84 native title bitmap. It uses the
WOLF wordmark cropped from the supplied title reference, with native OPERATION
and mode lettering, a red shaded logo, and quiet green menu panels. Its three
text rows stay at y=34,48,62, matching the existing joypad cursor and mouse hit
regions. The left gutter is reserved for the live selection crosshair.

The title region and its palette in `graphics.png` remain editable. Title art
is embedded in the UZE and adds no runtime code, RAM, SD dependency or animation
work. The bitmap uses the existing static-title scanout path; it does not
change the 30 Hz game simulation or 60 Hz aiming/cursors.

## Approved native rifleman redraw

`redraw/rifleman.png` is a 32 × 16 RGBA bitmap containing fourteen 4 × 8
sprite pieces. Edit it with a pencil at native resolution. Its layout follows
`sprite_origin()` in `tools/graphics.py`: four consecutive pieces form an
8 × 16 editing block. The first block is standing; the next block contains
walking legs and the upper hit pose; the third contains the lower hit pose
and falling limbs. The fourth finishes the falling body. These are shared
pieces, not independent animation frames. Keep the final two unused pieces
transparent.

The redraw adapts the approved generated study in `redraw/style-reference.png`.
`redraw/style-prompt.txt` records its original built-in imagegen prompt. The
native bitmap simplifies helmet, face, rifle, uniform and boots into readable
pixel clusters. Its colors are semantic source colors; the importer maps skin
to skin colors and uniforms to the existing mission palette. Surprise-attack
troops keep gray uniforms. No palette slots or runtime code are added.

Normal builds use `tools/native_redraw.py` to replace the complete shared
rifleman family in Communication Center, Jungle, Ammunition Dump and Surprise
Attack. It verifies all original piece shapes before touching packed data,
recolors mission variants, and mirrors each 4 × 8 piece individually. The
remaining enemy families are imported separately as described below.
Animation descriptors, anchor positions and collision boxes remain unchanged.

`graphics.png` also contains the packed versions of these pieces. Explicit
`--graphics assets/graphics` builds give that full editable sheet precedence;
default builds use the native files in `redraw/` directly. Neither build path overwrites
your editable PNGs or the original `baseline.png`.

Validate the native replacement contract with:

```sh
PYTHONPATH=build/python python3 tools/check_native_redraw.py
```

## Remaining enemy atlases

`redraw/enemies/` contains 21 editable 64 × 64 RGBA bitmaps: normal, flipped
and special forms for each of the seven mission atlases. Each uses the same
4 × 8 piece layout as the full sheet. `enemies.json` identifies which pieces
are imported; transparent unselected areas are intentionally unused. Paint
with the corresponding mission's palette swatches in `graphics.png`, with
fully transparent or fully opaque pixels. Preserve the canvas dimensions.
Keep corresponding redrawn pieces mirrored; the native checker verifies this.
Original reduced CHR retains its own source sampling phase in flipped forms.

This pass covers the remaining military families, including narrow walking
soldiers, sentries, prone and close-range troops, gray ambush troops, boats,
armored vehicles and helicopters. Small soldier heads, torsos and legs adapt
the approved rifleman clusters to the actual descriptor layouts. The Jungle
and Airport walkers use the normal CHR's left/right piece order; their walking
and hit poses are checked as complete connected bodies in both directions.
Larger soldiers use flat material clusters and selective shadows. This is
native pixel retouching, not new AI generation or a claim that every piece
was hand-drawn.

Vehicles, including special Airport aircraft, now retain their original
reduced pixels, preserving windows, rotors, hulls and wheels. The camp guard's
complete original family also retains its narrow head and original proportions.
`original_detail_indices` records these choices, and the native checker compares
them byte-for-byte with the original base atlas. An intentional future redraw
must update that declaration and be reviewed as assembled animation poses.

The Jungle close-range and Airport aircraft CHR are selected independently
from their ordinary forms. Civilian/prisoner/animal pieces and military pieces
shared with them are protected. The original rifleman PNG remains authoritative
for its complete family; these atlases do not overwrite that first pass.
Backgrounds, HUD and presentation are unaffected by default native-art builds.
The separate presentation generator makes tally/statistics cards with only
short headings, stat labels and numbers; explanatory paragraphs are omitted.

Ordinary builds import these PNGs without regenerating them. The separate
authoring tool can prepare another editable set from the supplied ROM and
source bitmaps:

```sh
PYTHONPATH=build/python python3 tools/prepare_enemy_redraw.py \
  --output build/another-enemy-set
```

It refuses to overwrite an existing manifest without `--replace`. That switch
discards edits in its selected output directory, so retain your painted PNGs.
The full `graphics.png` also includes the packed redraws, and explicit
`--graphics` builds continue to give that sheet precedence.
