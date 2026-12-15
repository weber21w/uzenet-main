# Pass 13 - Mode 18 sparse display-list run fast path

Hardware on Pass 12 is stable enough to play, but the foreground overrun guard
selects the SPI-free black field on roughly every other frame.  The same behavior
with only one visible rabbit shows that the dominant cost is per-raster-run
bookkeeping, not sprite pixel count.

The generic `M18_DISPLAY_LIST` compositor previously performed the expensive
RAM-tile setup for *every* raster run, even when no sprite touched that run:

- clear the 31-byte column-to-RAM-tile table,
- test all 31 source columns with variable 32-bit shifts, and
- revisit every sprite in the composite pass.

A 176-line arena plus the 16-line HUD normally has about 24-25 runs, while one
16x16 rabbit intersects only about 2-3 of them.  Pass 13 adds the same kind of
empty-row fast path already present in the non-display-list compositor.  When
`touched == 0`, the run now emits only its two-byte row-end sentinel, builds the
hot descriptor required by the raster, and advances immediately.

The foreground overrun guard remains enabled.  Therefore this change is safe to
test directly: if preparation now finishes inside vertical blank, no black field
is selected; if some case still overruns, the existing black fallback contains it
instead of allowing a crash.

No raster timing, arena/HUD geometry, game physics, sprite art, SPI map layout,
or collision data is changed.
