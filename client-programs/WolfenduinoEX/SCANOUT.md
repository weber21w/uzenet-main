# Native scanout and alternating black lines

Gameplay still renders all 128 columns and 64 unique rows. Each logical row
occupies two TV lines: one drawn line and one black line. The interrupt returns
to foreground work during the black line, as in DoomNew. Menus, automap, death
and text screens retain solid doubled rows. Loading retains its two-second
splash followed by one red progress line.

Both 1 KiB framebuffers now use the renderer's native vertical-page layout.
Scanout reads it directly. Presentation atomically exchanges two pointers in
24 CPU cycles, including return, eliminating the old transpose/copy entirely.
There is no display-buffer transfer to SPI RAM to overlap with scanout.
Foreground rendering and SPI work run between video interrupts instead.

The presentation wrapper services audio while waiting for active scanout to
finish. It swaps outside the viewport before allowing reuse of the old front
buffer. This also protects the renderer's temporary map/wall data in sBuffer.
The death static effect is incremental: it alone copies the displayed image
into the new draw buffer before adding static. Gameplay redraws completely.

The fast assembly path assumes the normal 128-line viewport starting at line
52. Only normal gameplay enables it; the variable-height loading viewport uses
the solid path. Changes are confined to the project's local kernel overrides.
The 240-cycle HSync mixer and its internal-SRAM audio rings are unchanged.

## Measured rendering

Same saved engine/world fixture, 16 views repeated twice, at 28,636,360 Hz.
Every 1,024-byte logical output matches the earlier wall-optimized build.
Times include video interrupt cost.

| Stage | Previous solid scanout | Native scanlines |
| --- | ---: | ---: |
| Scene projection | 636,565.59 cycles | 434,133.47 cycles |
| Rasterization | 1,003,521.31 cycles | 664,825.50 cycles |
| Combined | 57.27 ms | 38.38 ms |

That is approximately 33% less rendering time, or 49% more rendering throughput.
These are renderer measurements, not whole-game FPS. The wall stage remains
the largest raster cost (about 597,562 cycles). Reports are
`build/render-bench/optimized-walls.json` and `build/render-bench/scanlines.json`.

## Verification and builds

- `python Tools/test_scanout.py`: executes linked AVR assembly; verifies all
  64 rows against solid output, preserved foreground registers, balanced stack,
  identical horizontal alignment, 11-cycle pixel cadence, 1,820-cycle line
  timing, the one-line loader, and the copy-free pointer exchange.
- `python Tools/test_audio.py`: 864 active mixer cases, unchanged 240-cycle
  HSync body, no ISR SPI, assets, bank crossings, maps and frame pacing.
- `WOLF_VIDEO_CHECK=1` adds active-front-buffer integrity, safe pointer-swap,
  automap/pause mode transitions and cumulative death-static checks to
  `Tools/check_game_emulator.py`.

Build normally with `python Tools/build.py --skip-assets`. For a solid-line
gameplay comparison, use `--skip-assets --solid-video`; rebuild without
`--solid-video` to restore this release. Both builds use native pointer swaps.
No asset regeneration is needed. Music, effects, maps and sprites are unchanged;
audio remains fully preloaded rather than SD streamed.

Release flash: 60,034 bytes, leaving 1,406 below the bootloader limit.
Static SRAM: 3,550 bytes, leaving 546 for stack.
ROM payload SHA-256:
`5588c4e4a50c41882e1001f43e886eadb53c906d25ef294de9ed28558710b513`.
Unchanged PAK SHA-256:
`f9113fb34b9751404e7a4817be1d727b7053756caec4c7e2788de010b7dbe028`.

Timing and gameplay verification use the AVR model and CUzeBox emulator.
Physical-console appearance, frame rate and playback still require hardware
verification.

The final three-minute stress run advanced 3,438 game frames (19.10/sec),
versus 2,394 (13.30/sec) before this change. Faster simulation changes the
route and encounters, so this is an observed result rather than a controlled
FPS comparison. All six exercised doors, music loop wrap and both SFX lanes
passed with zero SPI faults or audio underruns. All 51 SFX slots passed on
both lanes (102 cases). The stack watermark retained 145 untouched bytes.
Twelve presentations passed the pointer/integrity audit; automap and pause
returned correctly to gameplay, and four death frames retained prior static.
See `build/adpcm/game-emulator-checks.json` and `sfx-emulator-checks.json`.
