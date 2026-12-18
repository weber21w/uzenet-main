# Pass 232: race-start banner band, human steering, harder Easy

## Screen band (split-screen rows with no raster change)

Each of the 25 eight-line row records already carries its own SPI map
address, so a band of screen rows can stream from a different SPI map just
by building those records differently. Only foreground C code changed;
nothing in the raster, mixer or HSync timing did.

* **Band state:** `rcproam_vm_band_rows`, `_addr`, `_stride` and `_sprites`
  (`rcproam_spivram_mode.c`).
* **Row addresses:** `RcProAmVmBuildRowAddresses()` points rows below
  `band_rows` at `band_addr + row*stride`.
* **Row heads:** `prepare_track_row_heads()` reads those rows' first two tile
  IDs from the band map.
* **Sprites:** cars are not blitted over the band unless `band_sprites` is
  set. A car touching the band is simply not drawn; clipping is per car, not
  per pixel.
* **Scroll:** the band shares the camera's fine X/Y, so it is pixel-exact when
  the camera is tile-aligned. The race start locks the camera that way.
* **SRAM:** the map and the band always share one 64 KiB SPI bank, so the
  25-byte `row_bank[]` is now a single `rcproam_vm_map_bank`. That gives 24
  bytes back to the stack.

## Race start

* **Countdown:** READY (red lamp, 1 s) → SET (red + amber, 1 s) → GO (green).
  Cars are held on the grid until GO. The camera is locked to the tile grid.
* **Banner art:** `tools/build_banner_tiles.py`. There are 53 tiles, using the
  free track tile IDs 195–247 in the same flash table:
  * a checkered strip;
  * a start-light tree with off/red/amber/green lamps;
  * 16×16 lettering for READY, SET and GO!

  Preview: `assets/banner_preview.png`.
* **Banner map:** SPI RAM 0x4000, 64 tiles per row.
  * Columns 0–27 hold the banner.
  * Columns 28–57 hold a copy of the track rows under it.
* **Slide-off:** 0.5 s after GO, the band's source column advances one tile
  per frame (28 frames). The banner slides off to the left while the real track
  scrolls in from the right. At column 28 the band shows exactly the track, so
  it is switched off invisibly. The camera is then handed back to the
  follow/look-ahead logic with the lead preset, so the view doesn't jump.
* **Restart:** START restarts the whole sequence.

## AI steering (replaces the Pass 230 hold/hysteresis)

The Pass 230 controller held a full-lock decision for 7–11 frames. That
rotated the car 30–45° per decision and the next decision reversed it: slow
laps (37–97 s on Easy) and visible wiggle.

The new controller works like a player on a D-pad:

* **One press per window.** A decision is made once per window (Hard 3–4,
  Normal 4–5, Easy 5–6 frames). It is executed as a single tap or hold of n
  frames, sized to the slip correction needed. A held button moves slip about
  3 units per frame.
* **Anticipation.** The aim is taken from where the car will be halfway
  through the window, so the driver leads a corner rather than reacting late.
* **No flicks.** Switching left↔right needs at least 4 neutral frames *and* an
  error 6 units beyond the dead band. Small opposite errors are left to decay
  on their own, as a human would.
* **Personality gain.** Steady slightly under-corrects (15/16), Hothead
  overshoots (21/16), Smooth is exact.

Host results (one car alone, no rubber band; `tools/ai_sim/tune2`, all checked
by `validate_pass232_banner_ai.py`):

| Difficulty | Average best lap | Taps per second | Left↔right swaps per second | Flicks |
|---|---|---|---|---|
| Easy | 31.8 s | 6–9 | 0.5–2.2 | 0 |
| Normal | 30.0 s | 6–9 | 0.5–2.2 | 0 |
| Hard | 28.7 s | 6–9 | 0.5–2.2 | 0 |

Best line pace is about 28.3 s. Easy was previously 37–97 s and stalled on
respawns.

## Status

| Check | Result |
|---|---|
| Sync errors, 3,000 frames | 0 |
| Late prepares | 0 |
| Frames without idle, 7,000 frames incl. countdown | 0 |
| Music bit-exact through countdown, slide and 60 s of racing | yes |
| Audio clipped samples | 0 |
| Flash | 57,834 bytes text (UZE record 61,952; about 3.5 KB left) |
| SRAM | `__bss_end` 0x1012, min SP 0x103C (42 bytes free) |

Flash and SRAM are now the limits for new features; see the plan in the chat
log for power-ups and wreck effects.
