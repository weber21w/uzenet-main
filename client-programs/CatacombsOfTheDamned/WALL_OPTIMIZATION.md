# Exact projection and wall-coordinate shortcuts

See [WALL_LINE_STRESS.md](WALL_LINE_STRESS.md) for subsequent wall-line changes
and broader tests that expose remaining frame-budget misses.

This follows the sprite optimization in `SPRITE_OPTIMIZATION.md`. Both default
ROMs have been rebuilt; SRAM front buffers and the music path remain unchanged.

## Changes

Beyond the existing projection lookup table, the rounded projection scale is
at most eight. Eight 16-bit thresholds now give exactly the same integer as
the original 32-bit division. For scale k, the threshold is
`floor(NEAR_PLANE * 512 / (2*k - 1))`. The near lookup tables are unchanged.
The optional build without a projection LUT uses a 16-bit division: the largest
rounded numerator is 33,023, which fits in an unsigned word.

Vector wall textures with unclipped coordinates already span 0..128, so their
two normalization divisions are skipped. Clipped textures retain the original
calculation. No raster rules, detail, view distance or artwork changed.

## Verification

- `python3 Tools/test_projection_c.py` compiles the actual projection helper and
  exhausts all 65,536 signed input depths for Standard, EX and no-LUT modes.
  All 196,608 results equal the original rounded division.
- Before and after AVR emulator runs capture SHA-256 hashes of all 1,024 bytes
  of the work framebuffer immediately before Display. All **636 hashes match**,
  as do map hashes, camera fixtures and active-enemy counts. Run
  `python3 Tools/compare_frame_buffers.py default/frame-budget-wall` to verify.
- Both Standard and EX build successfully. Instruction-level stack telemetry
  leaves 125, 154 and 123 bytes above static data for seeds 1234, beef and c07d,
  respectively, unchanged from the previous runs.

These tests cover generated first-floor scenes and explicit camera fixtures,
not physical hardware, later floors, boss encounters or multiplayer stress.

## Repeated 636-frame benchmark

Same seeds and workload as the two earlier reports: 60 stationary, 60 turning,
60 firing frames and 32 camera probes on each of three maps. Timings count
emulated AVR cycles, including scanout/audio interrupts, and exclude host waits.
Captures use the existing legacy instruction-level stack-probe emulator, whose
frame timings were previously verified against the normal emulator.

| Seed / scene | Previous FPS | Current FPS | Previous worst ms | Current worst ms |
|---|---:|---:|---:|---:|
| 1234 stationary | 28.85 | 30.24 | 42.17 | 33.31 |
| beef stationary | 28.13 | 30.08 | 42.68 | 33.38 |
| c07d stationary | 30.04 | 30.27 | 33.31 | 33.31 |
| 1234 turning | 29.77 | 30.03 | 42.38 | 33.31 |
| beef turning | 29.80 | 30.03 | 42.11 | 33.31 |
| c07d turning | 30.03 | 30.03 | 33.38 | 33.31 |
| All seeds firing | 30.03 | 30.03 | 33.38 | 33.38 |
| 1234 camera sweep | 30.03 | 30.03 | 36.40 | 33.31 |
| beef camera sweep | 30.03 | 30.03 | 35.19 | 33.31 |
| c07d camera sweep | 30.03 | 30.03 | 33.32 | 33.31 |

Frames over 34 ms: **100 → 0 of 636** (162 before the sprite optimization).
Worst frame: **42.68 → 33.382 ms** (48.47 before the sprite optimization).
Small excursions above 33.333 ms remain from video/pacing granularity; this
establishes roughly 30 FPS in this suite, not a universal locked-30 guarantee.
Short initial frames can push a scene average slightly above 30 FPS.

Exclusive division time in the stationary scenes drops from 2.63/3.45/1.96 ms
to 0.35/0.35/0.27 ms per frame. The optimization adds 74 bytes of flash to each
variant and does not increase static SRAM.

| Variant | Flash | Static SRAM | ROM SHA-256 |
|---|---:|---:|---|
| Standard | 61,198 | 3,698 | `8909fbfda2baf6c62be126b7d63a9a544f3ec5be3f7547d2d10047636c46cf81` |
| EX | 61,044 | 3,728 | `8eb0da4bb9f2a4fb9768519f1d01465951493ff9f4c1daae0b36204a5f244ebf` |

Raw captures: `default/frame-budget-wall/before-*` and `seed-*`. Summary:
`default/frame-budget-wall/summary.json`. Build output: `default/wall-build.log`.

To reproduce a capture under WSL, set `COTD_CAPTURE_PIXELS=1`,
`COTD_LEGACY_EMULATOR=1`, and `COTD_EMULATOR` to the absolute Linux path of
`../Amoebax/default/network-test/emulator/cuzebox`, then run
`python3 Tools/profile_frame_budget.py OUTPUT_FOLDER SEED`.
`COTD_ROM_DIR` optionally selects the directory containing the ROM and matching
ELF; it defaults to `default/`. Before captures use `default/wall-baseline/`.
