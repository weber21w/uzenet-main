# Iteration 55 status

Iteration 55 adds sprite-span command-list accounting to the Mode-3-like renderer cost estimator.

## Implemented

- Added `JOUST_VM3LIKE_SPRITE_SPAN_COMMAND_BYTES`, currently 12 bytes per command.
- Extended `JoustVideoMode3LikeScanlineCost` with:
  - `sprite_span_count`
  - `sprite_span_patch_bytes`
  - `sprite_span_command_bytes`
- Extended `JoustVideoMode3LikeCostEstimate` with whole-frame sprite-span totals:
  - `sprite_span_count`
  - `sprite_span_patch_bytes`
  - `sprite_span_command_bytes`
- Added worst-line span fields to the cost estimate:
  - `max_scanline_sprite_span_count`
  - `max_scanline_sprite_span_patch_bytes`
  - `max_scanline_sprite_span_command_bytes`
  - `busiest_span_scanline`
- Mirrored the new span-cost fields into `JoustVideoMode3LikeStats` so the desktop/Uzebox-facing runtime can inspect them without reaching into the full estimator.
- Cleared the internal sprite-span command buffer/count during `JoustVideoMode3Like_Init()`.

## Validation

- Extended `TestVideoMode3LikeCostEstimate()` so it independently rebuilds the span list for every scanline and verifies:
  - per-line span command count
  - per-line packed patch-byte count
  - per-line command-byte count
  - whole-frame totals
  - max/busiest span scanline fields
  - mirrored runtime stats
- Existing packed scanline renderer tests still compare direct packed output against the unpacked-render-plus-pack reference.

## Result

The renderer output is unchanged, but the port now exposes the workload that matters for the future custom AVR scanline routine:

1. 80 packed background bytes copied per scanline.
2. N compact sprite-span commands consumed on that scanline.
3. M packed bytes patched by span masks.

This gives us a concrete worst-line budget before replacing the desktop C renderer with an optimized C/assembly scanline implementation.
