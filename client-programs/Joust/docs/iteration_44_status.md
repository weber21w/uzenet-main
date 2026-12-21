# Iteration 44 Status

Focus: prepare the Mode-3-like backend for an actual scanline renderer by building per-scanline sprite-cell lists from the flat 8x8 sprite list.

## Added / changed

- Added `JoustVideoMode3LikeScanlineSprites`.
- Added 192 scanline-facing sprite lists, one for each 160x192 output line.
- Each scanline keeps up to `JOUST_VM3LIKE_MAX_SPRITES_PER_SCANLINE` 8x8 sprite cells.
- Scanline lists are sorted back-to-front by:
  - priority
  - Y position
  - X position
  - original sprite-cell index
- If a scanline exceeds the configured cell limit, the list keeps the higher-priority cells and records overflow.
- Added stats for:
  - max sprites per scanline
  - busiest scanline
  - busiest scanline sprite count
  - total scanline overflow count
- Added public accessors:
  - `JoustVideoMode3Like_RebuildScanlineLists()`
  - `JoustVideoMode3Like_GetScanlineSprites()`
- Added regression coverage for list validity, sorting, per-line coverage, and busiest-line stats.

## Why this matters

The existing flat sprite-cell list is fine for desktop debugging, but an Uzebox scanline renderer needs quick access to the cells touching the current line. This iteration adds that renderer-facing structure without changing gameplay or the neutral view layer.

## Still not done

- The actual custom video mode is still not implemented.
- The scanline lists store sprite-cell indexes, not pre-expanded per-line pixel spans.
- There is no cycle-budgeted AVR renderer yet.
- Palette tuning and graphics decode cleanup are still pending.
