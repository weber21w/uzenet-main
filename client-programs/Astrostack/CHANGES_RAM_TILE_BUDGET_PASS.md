# RAM Tile Budget Pass

- Corrected the Mode 3 tile-capacity guard: RAM + ROM tiles may use fewer than 256 indices; only totals above 256 are invalid.
- Reduced BASE from 30 RAM tiles / 28 sprite descriptors to 16 RAM tiles / 8 sprite descriptors.
- Reduced EX from 28 RAM tiles / 8 sprite descriptors to 16 RAM tiles / 8 sprite descriptors.
- Astrostack only renders six 8x8 particle sprites. Their X coordinates remain 8-pixel aligned and only Y moves by pixels, so each sprite can touch at most two background cells. Worst-case compositor demand is 12 RAM tiles; 16 leaves four tiles of margin.
- With 226 ROM tiles and 16 RAM tiles, the highest background tile index is 241, leaving indices 242..255 unused. This is valid and avoids wasting SRAM merely to fill the 8-bit namespace.
- Added validate_ram_tile_budget.py and updated the existing tile/audio validators for the 16-tile configuration.

Expected SRAM recovery relative to the previous configurations is large: BASE saves the RAM-tile pixel buffers, restore-list entries and excess sprite descriptors; EX saves 12 64-byte RAM-tile buffers while retaining its SPI-backed restore list.
