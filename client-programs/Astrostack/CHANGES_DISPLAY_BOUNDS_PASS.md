# Astrostack display-bounds pass

## Fixed

- The audio diagnostic footer previously drew `Y SONG B BACK` at tile row 26.
  With `SCREEN_TILES_V=26`, valid rows are 0 through 25, and every big-font
  glyph consumes two rows. That call wrote beyond VRAM.
- The Uzenet diagnostic screen also drew four metric rows at baselines 26 and
  28, producing larger out-of-bounds VRAM writes whenever the net-test screen
  was opened.

## Layout changes

- Moved the audio-test help lines to baselines 18, 20, 22, and 24.
- Repacked the Uzenet diagnostic data into two columns.
- All net-test information still fits on screen: link/session/host state,
  session ID, TX/RX counts, bad/deferred packet counts, RTT/average/misses,
  peak TX/RX bytes, deferred RX count, and active prelag.
- The final big-font baseline is now row 24 or earlier.

## Validation

Added an optional static layout checker:

```sh
cd default
make validate
```

It checks constant-position `DrawBigString()` and `DrawBigChar()` calls against
Astrostack's 30x26 tile display. Variable-position gameplay calls are not
claimed to be proven by this check.
