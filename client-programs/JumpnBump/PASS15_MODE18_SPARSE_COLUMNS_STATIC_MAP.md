# Pass 15 - sparse columns + immutable arena map fast path

Pass 14 hardware showed that compositor time scales with the number of distinct
8x8 cells touched by rabbits: two rabbits fit, three usually trip the black-field
overrun guard, while 8-pixel alignment can make three fit.

This pass keeps the 240x160 arena + 240x8 HUD raster and attacks foreground
CPU cost only.

* `M18_SPARSE_COLUMN_LIST=1` specializes the generic run allocator for the
  compile-time 16x16 / four-sprite profile. A run has at most 12 candidate
  columns, so it builds a sorted unique list instead of clearing/scanning all
  31 columns and performing variable 32-bit bit shifts on AVR.
* The same first pass records only sprites that actually intersect the run, so
  compositing does not repeat visibility/intersection work for inactive sprites.
* `M18SetStaticMap()` supplies the immutable 44x32 arena map from PROGMEM for
  foreground restoration and row-head caching. The active renderer continues
  to read its live map from SPI RAM, and the mutable HUD row remains SPI-backed.
* The black-field overrun guard remains enabled as an objective hardware timing
  indicator.

The prepared 16-bit row-pointer assets from Pass 14 remain unchanged for the
subsequent exact-row renderer work.
