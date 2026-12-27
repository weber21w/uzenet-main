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
replace it. A build without `--graphics` uses the original art. The converter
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
