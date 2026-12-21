# Iteration 28 status

This iteration redirects the port toward the real target: a platform-neutral gameplay core with a later Uzebox video/audio backend.

## Changes

- Added `include/joust7800_config.h`.
- Defaulted `JOUST_USE_7800_HSC` to `0`.
- Kept the Atari 7800 HSC routines compiled for reference, but default game-over and attract flow no longer calls the HSC path.
- Added `include/joust7800_view.h`.
- Added `src/view_tilesprites.c`.
- Added a 160-pixel-wide Mode-3-like view model:
  - 20 columns x 24 rows of 8x8 tiles
  - static tile IDs for HUD/message/platform/lava/bridge regions
  - sprite commands for birds, riders, eggs, pterrys, troll, player explosions, platform dissolve particles, and score popups
- Added tests for the tile/sprite view model.
- Added a test confirming the default build skips HSC calls even when the platform stub reports HSC-present.

## Notes

This does not replace the older MARIA-style render-list RAM path yet. That path remains useful as a reference for object ordering and score popup timing. The new `JoustViewFrame` structure is the intended bridge to an Uzebox renderer using a 160-wide custom Mode-3-like video mode.

SFX remains gameplay-scheduled only. Final Uzebox sound effects should be recreated manually against Uzebox's sound engine.
