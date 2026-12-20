# Pass 168 - frame ordering correction / flash background clarification

Pass 167 put `WaitVsync(1)` between game-state updates and camera/sprite preparation.
That was the wrong ownership boundary. Pass 168 uses the conventional ordering:

1. `WaitVsync(1)` starts the new preparation window.
2. Read input and run game logic.
3. Update camera state.
4. Call `ProcessSpritesCustom()` immediately.
5. The next `WaitVsync(1)` occurs only at the start of the following loop.

Thus there is no synchronization wait between the code that changes the camera/sprite
coordinates and the code that prepares those values for the next displayed frame.

`RAM_TILES_COUNT=0` refers only to the stock Uzebox/Mode-3 RAM-tile allocation. The
custom mode's pool remains `RCPROAM_VM_RAM_TILES=36`; keeping the stock count at zero
avoids allocating a redundant `ram_tiles[]` / `user_ram_tiles[]` pool.

Sprite background restoration has two distinct sources:

- mutable map tile IDs are read from SPI RAM, because the map/VRAM lives there;
- the corresponding 8x8 pixel graphics are copied directly from the flash tile table.

Adjacent map IDs are read in one SPI transaction (up to three IDs for a misaligned
16x16 sprite). No copy of the tile graphics is stored in SPI RAM.
