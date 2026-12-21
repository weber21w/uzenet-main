# Iteration 33 status

Adds a desktop debug preview renderer for the Uzebox-facing frame output.

## Added

- `uzebox/joust_uzebox_debug.h`
- `uzebox/joust_uzebox_debug.c`
- `tools/dump_uzebox_preview.c`
- `make preview`

## Debug renderer behavior

- Consumes `JoustUzeboxFrame`, not MARIA/display-list data.
- Dumps a compact ASCII tile/sprite overlay to `generated/joust_uzebox_preview.txt`.
- Dumps a simple binary PPM preview to `generated/joust_uzebox_preview.ppm`.
- Renders the full planned 160 x 192 frame size.
- Draws 20 x 24 8x8 tile cells first.
- Overlays emitted 8x8 Uzebox sprite cells in backend priority order.
- Uses placeholder flat colors only; this is a placement/debug tool, not final art.

## Tests

Added `TestUzeboxDebugPreviewRenderer()` to verify:

- RGB preview output for background/platform cells.
- RGB preview output for a player sprite cell.
- ASCII preview file write path.
- PPM preview file write path.

## Build check

Passed:

```sh
make clean && make test
make preview
make && ./joust7800_port
```

Output:

```text
gameplay tests passed
wrote generated/joust_uzebox_preview.txt
wrote generated/joust_uzebox_preview.ppm
P0 state=04 x=46 y=A0 score=000000 lives=04
```
