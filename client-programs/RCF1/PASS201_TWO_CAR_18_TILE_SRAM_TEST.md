# Pass 201 - two-car 18-tile SRAM-headroom test

Pass200 hardware result: the single-camera build scrolls correctly, but the two
car sprites progressively corrupt into remote garbage fragments and the program
eventually crashes. This is consistent with SRAM/stack corruption as well as a
compositor race.

The two-car diagnostic had deliberately retained `M18_RAM_TILES=36` so earlier
workload tests changed only sprite count. That is no longer useful: two disjoint
16x16 cars can touch at most 2 * 3x3 = 18 source cells.

Pass201 therefore changes only the normal pool default from 36 to 18 tiles.
This frees 18 * 64 = 1152 bytes of static SRAM while retaining the exact Pass200
single-camera raster, two sprites, packed 4bpp palettes, AVR palette blitter,
SPI map reads, fresh-VSync scheduling and no-SD/no-ADPCM normal build.

If hardware becomes stable, the crash was memory headroom rather than the
palette blitter. Four-car support will then need a lower-memory scratch strategy
instead of simply restoring a 36-tile permanent pool.
