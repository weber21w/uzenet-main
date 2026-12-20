# Minimap verification

The renderer alternates two complementary checkerboards per completed game
frame. It never skips the whole minimap on alternate frames. Unsampled pixels
retain the freshly rendered world; markers stay solid. Its one-byte phase is
independent of simulation/transport state and toggles per draw, so missing a
VSync cannot freeze one half.

Native pixel-reference tests cover both phases, bounds, every local slot,
world edges, mirrored courses, and nearby remote driver markers. Optional
`UFO_MINIMAP_PREVIEW_DIR` exports both rendered phases for visual inspection.

The isolated AVR benchmarks use the normal Mode 23 video interrupt workload,
existing kernel, a fresh local emulator config, and generated benchmark ROMs.
No live-game state is injected. Compare 1.2.0's source with the current source:

```sh
python3 Tools/benchmark_minimap.py --before-source /path/to/1.2.0/UfoRace.c \
  --emulator /path/to/cuzebox --kernel /path/to/uzebox-master/kernel \
  --output build/minimap-benchmark
```

Use `--scene full-frame --draws 600` for the starting-grid render loop, including
WaitVsync and Display. The minimap-only default is 4,000 draws. Results count
hardware VSync ticks in emulated AVR code, not host process elapsed time.

Measured minimap: 952 -> 308 VSync ticks (3.97 -> 1.28 ms/draw, about 3.09x).
Full-frame scene: 724 -> 623 ticks for 600 frames (about 49.7 -> 57.8 FPS).
Physics/network work and other scenes affect the total. This does not guarantee
60 Hz on physical Uzebox hardware. Benchmark ROMs are never release artifacts;
distribution remains a single padded UFORACE.UZE with embedded data.

The figures above describe 1.2.0 -> 1.2.1. Version 1.3.0 optimizes the remaining
renderer and meets the tested 60 Hz scanout budget; see RENDERER_TEST.md.
