# Iteration 36 status

This iteration connects the Uzebox-facing runtime to the provided Video Mode 24 public interface.

## Added

- `videoMode24.h`
  - mirrors the public interface:
    - `extern u8 *vram`
    - `SetVramPointer(u8 *ptr)`
    - `ClearVram(void)`
  - uses a desktop fallback include path so tests can build without the Uzebox kernel.

- `videoMode24_stub.c`
  - weak desktop/linker compatibility definitions for `vram`, `SetVramPointer()`, and `ClearVram()`.
  - real Uzebox/kernel symbols can override these later.

- `joust_video_mode24_rle.c/.h`
  - consumes the existing neutral `JoustUzeboxFrame`.
  - rasterizes the 20 x 24 tilemap plus 8 x 8 sprite cells into a 160 x 192 indexed-color row buffer.
  - emits timer-terminated `[color][len]` RLE rows.
  - forces the last run of each row to length `255`.
  - calls `SetVramPointer()` when presenting.

## Build changes

- Desktop `uzebox-port-check` now runs through the Mode 24 RLE presenter.
- `default/Makefile` now defaults to `VIDEO_MODE=24`.
- The old Mode-3-like frame model still exists as a reference/scaffold, but the active Uzebox runtime path now targets Mode 24 RLE.

## Notes

The RLE renderer currently uses solid placeholder colors for tiles and sprite cells.  It is a backend bridge, not final art conversion.  Real sprite/tile pixel data can replace the placeholder color mapper without touching gameplay.
