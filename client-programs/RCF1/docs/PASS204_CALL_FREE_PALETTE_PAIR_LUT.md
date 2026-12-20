# Pass 204 — call-free palette pair LUT

Hardware results established two separate timing cliffs: Pass202 was stable when the camera was stationary but could fail while scrolling; Pass203 could fail even at camera 0,0 and became more stable while continuous scrolling changed the RAM-tile footprint. The Pass203 per-run assembly helper therefore was not a valid optimization despite reducing packed-source reads.

Pass204 returns to Pass202 / Pass169 scheduling and allocator code and removes the helper completely. For each of the four car palettes, a 256-entry PROGMEM table maps one packed 4-bpp source byte directly to two final BBGGGRRR bytes. The low byte corresponds to the source high nibble (left pixel), the high byte to the source low nibble (right pixel).

The copy loop is inlined C. It handles an odd starting source X, then emits aligned pixel pairs, then an optional one-pixel tail. Palette and source-row bases are hoisted outside the run loop. This costs 2048 bytes of flash tables, but keeps one shared 2176-byte packed rotation set and removes the repeated source-byte read / nibble extraction / palette-address work without function-call overhead.

The Mode18 raster, 36-tile pool, Pass169 sparse allocator, fresh-VSync recovery, camera logic, map reads and row-head cache are unchanged.
