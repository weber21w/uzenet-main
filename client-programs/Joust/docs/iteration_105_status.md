# Iteration 105 status

## Focus

Continue the Mode 13 visual-readiness pass after the corrected iteration 104 preview. This pass wires real HUD/message character tiles into the neutral view and generated Mode 13 background bank so the preview no longer has to reserve large blank HUD/message spans.

## Changes

- Added a live view-tile glyph range (`JOUST_VIEW_TILE_GLYPH_BASE`) for RAM-backed HUD/message character codes.
- Added a matching Uzebox background tile range (`JOUST_UZEBOX_TILE_GLYPH_BASE`) so dynamic HUD characters map into real Mode 13 background tiles.
- Updated the view builder to render:
  - the score/life HUD from `HudDisplayStringBuffer`,
  - the overflow P1 life-icon slots on the row below the score,
  - active message lines from `MessageLine0Buffer` through `MessageLine3Buffer`.
- Added generated 5x7 Mode 13 glyph tiles for:
  - both score digit families,
  - both life-icon codes,
  - A-Z message characters.
- Kept generic HUD/message semantic tiles black; they are now placeholders only, while live text uses the new glyph range.
- Updated ASCII preview output to show digits, letters, and life icons rather than generic `h`/`m` tiles.
- Added tests for glyph tile mapping and generated glyph visibility.

No gameplay, scoring, collision, AI, or physics behavior was changed.

## Validation

- `python3 -m py_compile tools/*.py`
- `make test`
- `make mode13-assets-check`
- `make preview`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `make -n -C default`

## Remaining visual work

- Replace fallback rider silhouettes with exact decoded source artwork.
- Improve platform/bridge/lava tile patterns against the original display data.
- Implement score-popup glyphs; they still use the sprite/HUD bank path and remain transparent.
- Integrate these generated Mode 13 banks into the actual native AVR Mode 13 presenter.
