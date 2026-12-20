# Pass 203 - Pass169 allocator with pairwise palette runs

Hardware feedback on Pass202 showed that all four 36-tile cars were stable and
scrolling worked, but sustained camera scrolling eventually crashed. With the
camera stationary it did not crash. A direct Pass169/Pass202 diff showed the
camera, allocator, raster and frame scheduler were unchanged; the only hot-path
addition was per-pixel packed-4bpp palette expansion.

Pass203 retains the actual Pass169 four-car/36-tile allocator, raster and fresh-
VSync scheduler. Palette expansion is changed only for speed:

- palette base is resolved once per car;
- source-row base is resolved once per sprite row;
- a C-callable AVR helper consumes packed pixels in pairs;
- the pair loop performs one source LPM plus two palette LPMs for two pixels,
  rather than re-reading the packed source byte once per pixel;
- odd run heads and one-pixel tails are handled explicitly;
- mask walking, RAM-tile allocation, SPI map reads and publication are unchanged.

The test remains four fixed-orientation cars colored Red, Green, Blue and White.
No SD/FAT, ADPCM, display-list, generic Pass170 compositor, or gameplay field
guard is active.
