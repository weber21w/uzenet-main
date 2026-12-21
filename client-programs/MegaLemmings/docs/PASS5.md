# Pass 5 - From engine demo to game

Pass 5 turns the stable eight-skill prototype into a playable multi-level game.

## Added

- Title screen and level selector.
- Three converted Lix tutorial levels.
- Per-level crowd size, rescue requirement, release interval, hatch, exit, and
  classic-skill inventory.
- Skill counts that decrement only on successful assignment.
- Level clear and failure states.
- Next/retry/return-to-level-select flow.
- Full level reload on restart.
- 1bpp steel collision map and steel-aware destructive terrain operations.
- 512x192 storage canvas with camera limits taken from each actual level.
- Tiny 3x5 UI font for menus and counters.

## Why the canvas grew to 192 pixels

The first useful Lix tutorials are 640x256 or 640x320. At a 1/2 conversion scale
they become 320x128 or 320x160. A 512x192 storage canvas therefore accepts them
without changing the 80x64 display mode or introducing another scaling stage at
runtime.

## ROM data strategy

Each level stores four compressed 1bpp masks. This is intentionally independent
of the runtime SPI layout, so the exact same streams can later be read from SD
or an appended ROM dependency without changing physics or rendering.
