# Pass 172: Mode 18 sprite view masks

`M18_SPRITE_VIEW_MASKS` is an optional compile-time extension to the Pass-171 display list. It is intended for true split-screen games without making screen-space overlays difficult.

## API

When enabled, `M18Sprite` gains `uint8_t view_mask` and `M18DisplayListEntry` gains `uint8_t view_mask`. The list gains `M18_DL_CMD_SET_VIEW`.

```c
#define VIEW_P1 M18_VIEW_BIT(0)
#define VIEW_P2 M18_VIEW_BIT(1)

M18DisplayListEntry split[] = {
    { 0,  M18_DL_CMD_SET_VIEW,   0,  0, VIEW_P1 },
    { 96, M18_DL_CMD_SET_CAMERA, p2x, p2y, 0 },
    { 96, M18_DL_CMD_SET_VIEW,   0,  0, VIEW_P2 },
    { M18_DL_END_SCANLINE, 0, 0, 0, 0 }
};

car1.view_mask = VIEW_P1;
car2.view_mask = VIEW_P2;
overlay.view_mask = M18_VIEW_ALL;
```

Camera and view state are independent. Several commands may share a scanline, so a split can switch camera and logical sprite view together without inventing a combined command.

## Cost model

Filtering occurs in foreground frame preparation, before destination coverage is marked. Sprites excluded from a section therefore allocate no RAM tiles there and are not composited. The raster assembly, hot-row format, run selector, pixel cadence, and HSync timing are unchanged.

The persistent cost when enabled is one byte in each user sprite descriptor and one byte in each display-list entry. There is no per-raster-run view array because the view state is consumed while the foreground compiler builds each run.

## Semantics

- The default section mask is `M18_VIEW_ALL`.
- `M18_DL_CMD_SET_VIEW` replaces the current section mask.
- A sprite is visible when `(sprite.view_mask & current_view_mask) != 0`.
- `M18_VIEW_ALL` is appropriate for HUD/decorative overlays that should cross a split.
- A player/world object should normally use only the bit(s) for the viewport(s) in which it exists.
- Sprite coordinates remain screen-space and are never camera-adjusted by Mode 18.
