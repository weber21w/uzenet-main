# Pass 197 - two-car workload test

This pass changes only the active diagnostic sprite count from four cars to two cars.

- Active cars: red and green.
- The packed 4-bpp MegaBomber-style palette assets are unchanged.
- The Mode-18 raster, camera, scroll rate, one-second static hold, frame-overrun guard, and sprite compositor are unchanged.
- `M18_RAM_TILES` remains at the existing build value (36 by default); it is intentionally not reduced so RAM-tile configuration is not another test variable.
- SD/FAT remains absent from the normal build.

Interpretation on hardware:

- If alternating black frames disappear or become much less frequent, car compositing/preparation cost is exceeding the available preparation window in the four-car build.
- If the cadence is unchanged, the dominant overrun is elsewhere (camera/map preparation or guard timing), not proportional to sprite count.
