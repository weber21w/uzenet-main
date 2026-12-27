# Astrostack Runtime Playability Pass

This pass fixes the first emulator-tested single-player defects.

## Fixes

- CPU input is now resolved by the AI slot's `pawn` field instead of indexing the one-entry `ai[]` array with player number 1.
  - Fixes the CPU remaining stationary at every difficulty.
  - Removes the out-of-bounds `ai[1]` read introduced when `MAX_AIS` was reduced to one.
- The CPU difficulty menu now fades in after the title screen fades out.
  - Fixes the black screen seen immediately after selecting `SINGLE`.
- `DrawWell()` now applies the correct left/right VRAM offset.
  - Fixes player 2 being redrawn over player 1 after leaving pause or any other full-screen redraw.
  - Prevents a well from appearing wrong until later block updates gradually repair it.
- READY/countdown overlays now:
  - use centered `READY` and `GO` text without `[`/`]` filler glyphs;
  - clear with the actual black well tile instead of a border tile;
  - use a shared bounded overlay-clear helper.
- Removed the single-player `AI E/N/H/X` HUD diagnostic. The CPU well uses the normal `P2` label.
- AI planning now starts during the countdown and processes two candidate simulations per frame, so the first CPU move should be ready near GO instead of several seconds later.

## Expected test results

1. Selecting `SINGLE` immediately displays the CPU difficulty menu.
2. One START press at READY starts both wells' countdown.
3. The CPU begins moving after its search completes.
4. Entering and leaving pause redraws both wells in their correct positions.
5. READY/GO no longer show question-mark-like filler glyphs or leave non-black tiles in the well.
