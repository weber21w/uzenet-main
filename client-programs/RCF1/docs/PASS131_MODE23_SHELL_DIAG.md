# Pass 131 — proven Mode23 frame-shell diagnostic

Pass130 still produced only the brief blue startup diagnostic followed by black,
even though the active renderer had been replaced by a constant-color 240-pixel
loop. That clears the SPI tile fetcher and the RC Pro-Am hot renderer themselves.

Pass131 removes the pass126-130 frame-takeover scheme entirely and replaces it
with the established full-frame shell used by working Uzebox Mode12/Mode23-style
custom video modes:

- `WAIT 1345` from video-mode entry;
- `rcall hsync_pulse` for every active scanline;
- the standard `281 - AUDIO_OUT_HSYNC_CYCLES` pre-render wait;
- the standard 68-cycle post-render wait;
- the same fixed row-state cadence;
- one final `hsync_pulse`;
- set VSYNC/field flags and clear OCF1A before returning.

For maximum isolation, the scanline renderer is the known Mode23 128-pixel row
shape reading a fixed 16-byte row of `0xff`. It should therefore produce a
stable 128-pixel-wide white rectangle for 224 scanlines. No SPI VRAM read or
RC-Pro-Am tile renderer is used during active video.

Interpretation:

- stable white rectangle: stock custom-mode frame shell + current mixer are good;
  rebuild the 240-pixel SPI renderer on this shell;
- blue then black: the remaining fault is in custom mixer/build integration, not
  the RC-Pro-Am tile renderer or pass126-130 takeover bookkeeping.
