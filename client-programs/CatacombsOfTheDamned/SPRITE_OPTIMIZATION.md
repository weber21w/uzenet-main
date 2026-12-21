# Sprite and outline optimization

For the subsequent projection/wall optimization and newer ROMs, see
[WALL_OPTIMIZATION.md](WALL_OPTIMIZATION.md).

The default Standard and EX builds now expand each distinct source sprite column
into vertical byte masks, then combine transparency, fill and outline masks eight
pixels at a time. Three rotating columns preserve the original sampling delay,
clipped edges, occlusion restarts and final two outline columns. The SRAM front
buffer, wall renderer, MIDI path and sprite artwork are unchanged.

`SpriteOutline.inc` is included by `Draw.c`. The build dependency and network
compatibility hash include this source. The non-outline sprite path is unchanged.

## Raster verification

Run `python3 Tools/test_sprite_outline_c.py` under Linux/WSL with gcc. It compiles
the actual replacement and frozen original C routines into host libraries and
compares all 1,024 framebuffer bytes, plus surrounding guards, across 30,000
deterministic randomized cases. Coverage includes scales 3–64, clipping on every
edge, inverted colours, sparse and dense sprites, full visibility and fragmented
wall occlusion, over random existing framebuffer contents. All cases pass.

This is host-C raster parity, not a hardware capture. AVR builds and emulator
timing/stack runs provide separate target validation.

## Same 636-frame benchmark

The protocol, seeds and fixtures match `FRAME_BUDGET.md`. Results are in
`default/frame-budget-sprite/seed-*/result.json` and `summary.json`; the original
captures remain in `default/frame-budget`. These are emulated AVR CPU timings,
not host execution speed. Camera probes teleport within each generated map.

| Seed / scene | Before FPS | After FPS | Before worst ms | After worst ms |
|---|---:|---:|---:|---:|
| 1234 stationary | 24.55 | 28.85 | 45.37 | 42.17 |
| beef stationary | 25.55 | 28.13 | 44.49 | 42.68 |
| c07d stationary | 30.07 | 30.04 | 33.31 | 33.31 |
| 1234 turning | 29.11 | 29.77 | 45.50 | 42.38 |
| beef turning | 29.24 | 29.80 | 44.95 | 42.11 |
| c07d turning | 30.03 | 30.03 | 35.10 | 33.38 |
| All seeds firing | 30.03 | 30.03 | 33.38 | 33.38 |
| 1234 camera sweep | 30.03 | 30.03 | 47.35 | 36.40 |
| beef camera sweep | 30.03 | 30.03 | 46.44 | 35.19 |
| c07d camera sweep | 29.57 | 30.03 | 48.47 | 33.32 |

Frames exceeding 34 ms fell from **162 to 100 of 636**. The worst sampled frame
fell from **48.47 to 42.68 ms**; stable 30 FPS is not yet achieved. Camera sweep
averages can conceal alternating long and short frames.

The previous worst case (c07d, camera 10, cell 29,20, heading 64, eight enemies)
now takes 954,027 cycles / 33.315 ms, versus 1,387,920 / 48.467 ms.
Its outline routine plus column expansion takes 131,806 exclusive cycles versus
375,220 previously, a 64.9% reduction. These exclusive figures exclude generic
memcpy/memset helpers and interrupts. Rendering stage elapsed time, including
interrupts, dropped from 1,339,965 to 810,632 cycles.

The 1234 stationary scene's exclusive sprite cost falls from 4.65 to 2.12 ms per
update; division still takes 2.63 ms. Wall work and division remain useful next
targets. Long stage timings include scanout/audio interruptions.

## Build and memory

Both default variants build successfully with bundled music and SPI video off.
The change saves 238 bytes of flash in each variant; static SRAM is unchanged.

| Variant | Flash bytes | Static SRAM bytes | ROM SHA-256 |
|---|---:|---:|---|
| Standard | 61,124 | 3,698 | `aa8cbf05b9ebb5834ea14b0eb946d25e037269500399ae9032eca1d3b4fbe3f1` |
| EX | 60,970 | 3,728 | `b4cef3d97ebe1f3b56f1b35129ab40cd0d9335476c36ff41b837b18e565e947e` |

The new routine uses 48 bytes of temporary column masks on the stack. A separate
instruction-level stack-probe emulator replay of the c07d scenes through the
previous worst camera frame leaves 123 bytes between static data and the deepest
observed stack. Its frame timings exactly match the normal emulator run.
Full 212-frame replays of 1234 and beef leave 125 and 154 bytes respectively.
All three map hashes, camera fixtures and active-enemy counts match the baseline;
the stack emulator exactly reproduces every repeated frame's stage timings.
This covers the measured scenarios, not a proof for all later floors/multiplayer.

The normal emulator lacks STACK_PROBE; the profiler now treats it as optional.
For the existing legacy probe build, use `COTD_LEGACY_EMULATOR=1` and set
`COTD_EMULATOR` to `../Amoebax/default/network-test/emulator/cuzebox` (absolute
Linux path). Stack captures are under `default/frame-budget-sprite/stack-*`.
