# Packed wall rendering optimization

After map/descriptor batching, the wall rasterizer dominated the fixed-view
profile: about 46 ms of the 50 ms raster stage. It walked each wall pixel,
repeatedly calculating physical shading and advancing the packed texture reader.

The new path calculates a texel's alternating physical bit pattern once, then
writes its entire vertical run into page masks. It retains the original integer
texture sampling, side shading, dithering, clipping, and forced bottom-edge
pixel. Hidden rows are skipped arithmetically; run lengths use an exact bounded
multiply/shift in place of a software divide. Full pages are still committed
once with masked writes, preserving all pixels outside the wall.

## Fixed-world benchmark

The same engine and bank-0 fixture was restored for each of 32 renders:
two positions, eight directions, and two repeats. All 1,024 framebuffer bytes
match the reference for every render. Measurements include video/audio
interrupts and use the normal release build, without SPI counter overhead.

| Stage | Reference | Optimized |
|---|---:|---:|
| Scene setup | 22.23 ms | 22.23 ms |
| Rasterization | 50.36 ms | 35.04 ms |
| Combined rendering | 72.59 ms | 57.27 ms |

Combined rendering takes **21.1% less time**, equivalent to
26.7% more rendering throughput. Rasterization takes
30.4% less time.
These are rendering-only figures; gameplay updates, presentation, and pacing
also contribute to the complete frame. No renderer geometry or sprite paths
were changed. Smaller differences in unchanged stage timings come from the
placement of interrupts relative to the debugger markers.

Timing detail and per-view pixel hashes are in
`build/render-bench/reference-walls.json` and
`build/render-bench/optimized-walls.json`. The previous benchmark and firmware
were preserved under `build/render-next-baseline/`.

## Content and resource budget

All maps, sprites, weapons, music and SFX are retained. WOLF3D.PAK is byte-for-
byte unchanged. Audio continues to preload into SPI RAM; its scanline mixer
reads only internal SRAM. Existing foreground audio refill points are retained.
The one-scanline loading mode is also unchanged.

The final ROM uses 59,774 bytes, leaving 1,666 below the bootloader limit.
Static SRAM uses 3,542 bytes, leaving 554 for stack. Relative to the incoming
build, this costs 80 flash bytes and 8 static SRAM bytes. There is no additional
SPI RAM requirement. `--reference-walls` retains the prior rasterizer for A/B
builds; the span path is enabled by default.

## Validation and reproduction

- `python Tools/test_wall_raster.py`: 1,081,344 cases against a simple pixel-at-
  a-time reference, covering all texture columns, both wall orientations,
  both screen parities, every runtime height, clipping, and untouched pixels.
- `python Tools/test_audio.py`: assets, native bank-crossing transfers, capacity
  checks, map cache, frame pacing, and 864 AVR mixer timing cases. The HSync
  mixer retains its 240-cycle body and performs no SPI accesses.
- `Tools/check_game_emulator.py`: byte-identical loaded audio, intro/GET PSYCHED
  transitions and loading viewport restoration, plus the tests below.

To capture a fresh matching A/B fixture in PowerShell:

```powershell
python Tools/build.py --skip-assets --reference-walls
$env:WOLF_RENDER_BENCH='baseline'
python Tools/check_game_emulator.py
python Tools/build.py --skip-assets
$env:WOLF_RENDER_BENCH='optimized-walls'
python Tools/check_game_emulator.py
Remove-Item Env:WOLF_RENDER_BENCH
```

For the gameplay/audio regression:

```powershell
$env:WOLF_STRESS_SECONDS='180'
$env:WOLF_AUDIO_LOOP_CHECK='1'
$env:WOLF_SFX_SWEEP='1'
python Tools/check_game_emulator.py
```

Final ROM payload SHA-256: `ce314ed0c630bb43dce3f283925fafe642103f27ab44a9f0d84be1308ab824da`.

PAK SHA-256 (unchanged):
`f9113fb34b9751404e7a4817be1d727b7053756caec4c7e2788de010b7dbe028`.

## Final gameplay/audio result

The final ROM passed 10,800 video fields (three minutes) of walking, doors,
turning and firing. It advanced 2394 game frames, averaging
13.30 updates/sec, compared with
9.73 in the incoming build's same-duration input
schedule. Faster simulation changes positions and encounters, so this is an
observed gameplay result, not a controlled percentage speedup. Use the fixed-
world render benchmark above for the controlled comparison.

There were zero SPI faults, zero music/SFX underruns, and a successful music
loop wrap. The debugger-injected SFX sweep passed all 51 slots on both lanes
(102 cases), including overlapping lanes with music. The final stack canary
retained 187 untouched bytes. Reports are
`build/adpcm/game-emulator-checks.json` and
`build/adpcm/sfx-emulator-checks.json`.

These are bounded emulator checks. Physical-console frame rate and playback
remain to be checked on hardware.

The subsequent native scanout and alternating black-line optimization is
documented in [SCANOUT.md](SCANOUT.md).
