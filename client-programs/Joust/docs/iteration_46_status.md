# Iteration 46 status

This pass adds a tile dirty-region system for the 160x192 Mode-3-like renderer.

## Added

- Per-tile dirty flags for the 20x24 background tilemap.
- First-frame full-dirty behavior so a real renderer can initialize VRAM even when the first frame contains many zero/empty tiles.
- Subsequent-frame change detection against the previous linear tile VRAM.
- Dirty-region bounding box metadata:
  - dirty tile count
  - min/max dirty tile column
  - min/max dirty tile row
- Manual renderer-facing helpers:
  - `JoustVideoMode3Like_GetDirtyTiles()`
  - `JoustVideoMode3Like_GetDirtyRegion()`
  - `JoustVideoMode3Like_IsTileDirty()`
  - `JoustVideoMode3Like_ClearDirtyTiles()`
  - `JoustVideoMode3Like_MarkTileDirty()`
  - `JoustVideoMode3Like_MarkAllTilesDirty()`

## Why this matters

The future Uzebox renderer should not have to blindly rebuild/copy all 480 background tiles every frame. Static platforms/lava/HUD can stay in VRAM while dynamic changes such as bridge burn, platform dissolve/spawn highlights, messages, and HUD updates can be copied selectively.

The sprite path remains scanline-list based and is rebuilt every frame for now.

## Verified

- First Mode-3-like frame marks all 480 tiles dirty.
- Unchanged follow-up frame marks zero tiles dirty.
- Manual dirty marking deduplicates repeated marks and updates the bounding rectangle.
- Existing scanline rendering and optional Mode 24 RLE bridge still build.
