# Pass 199 - normal video build removes the full-field guard

Hardware results from Passes 197 and 198 showed the same alternating black field
with two cars even after replacing the C palette loop with the MegaBomber-style
AVR 4-bpp blitter. This rules out palette expansion as the cause of the black
cadence.

The Pass195 guard was being asserted immediately after `WaitFreshVsync()`. That
returns during the blanking interval, before the upcoming visible raster samples
`m18_loading_raster`. Consequently the renderer can see the guard and choose the
SPI-free black path for the entire upcoming field even when preparation itself is
not a full-field operation. The guard therefore changes visible cadence by design.

Pass199 changes only the normal-build policy:

- default `M18_LOADING_RASTER=0`;
- the normal two-car video test contains no loading-raster branch at all after
  preprocessing;
- `WaitFreshVsync()` remains the overrun recovery mechanism established in
  Pass169;
- `storage-test` and `adpcm4` explicitly request `M18_LOADING_RASTER=1`, so the
  shared-SPI SD loader retains its safe raster;
- the Pass198 AVR palette blitter, car palettes, camera path, scratch pool and
  two-car workload are unchanged.

This is a controlled hardware test. If flicker disappears, restore four cars in
the next pass. If the build crashes instead, frame preparation is genuinely
colliding with the single-buffer live renderer and the next step is staged or
double-buffered publication rather than another raster guard.
