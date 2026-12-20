# Pass 140 - SPI tile IDs to flash tile pixels

Pass139 proved the 30-byte sequential SPI tilemap stream on hardware. Pass140 preserves that exact map-address and SPI cadence and replaces the diagnostic eight-pixel color hold with real 8x8 direct-color flash-tile rows.

The aligned ROM-only raster is exactly six CPU clocks per pixel. Tile N+1 is received at pixel 0 of tile N, its `tile_id * 64 + row_base` pointer is assembled during pixels 1-3, installed at pixel 6, and its pixel 0 is prefetched at pixel 7. The terminal BRNE slot clears r1 so the visible shell still receives AVR's zero-register convention.

No RAM-tile overrides, fine-X scroll, or ADPCM4 sharing is enabled in this pass.

The larger flash setup makes the outer backward BRNE exceed AVR range, so this build uses BREQ/RJMP and reduces the post-render wait from 34 to 33 clocks. Both continue and final paths remain cycle-equivalent to pass139.
