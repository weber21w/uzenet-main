# Precomputed visibility

The renderer visits a square of map cells, rather than casting rays that stop
at the first wall. Increasing that square therefore used to add map reads,
frustum checks and wall setup even in enclosed rooms. The 24x24 range now uses
an offline potential visibility table to skip cells hidden behind static walls.

## Storage and generation

`Tools/build_visibility.py` generates 1,024 masks per level, one for each 2x2
player-position region. Each mask covers all 64x64 destination cells in 512
bytes. Generation uses continuous static wall runs and analytic intersection
bounds for the entire source rectangle and destination square. It rejects a
cell only when every connecting line crosses a solid run. Doors, pushwalls
and other dynamic geometry never act as occluders in these tables. Closed
doors therefore leave some extra work, but opening them cannot invalidate
the visibility table.

Normal asset builds include these tables automatically. To rebuild just the
tables in an existing pack, run `python Tools/build_visibility.py`. Results are
cached by source-map content and generator version under `build/visibility`.

- PAK v4 contains resource IDs 0x400 through 0x43b: 512 KiB per level, 30 MiB total.
- The current level's table loads into SPI banks 32 through 39 (0x200000).
- The existing 4 MiB SPI chip is sufficient. Music remains fully preloaded
  below 0x200000; a compile-time check guards against overlap.
- The active 512-byte mask occupies the idle draw buffer during scene setup.
  It adds no permanent internal SRAM. Distant map chunks reuse the map's
  existing 32-byte stream buffer and are fetched only when needed.
- The expanded resource directory occupies bank 0, 0xa000 through 0xafff.
- Static SRAM remains 3,556 bytes with 540 bytes allocated for stack. ROM
  occupies 61,356 bytes, leaving 84 below the bootloader limit.

Install both `default/Wolfenduino.uze` and `default/WOLF3D.PAK`. The old v2/v3
packs are incompatible. All 109 original resource payloads remain byte-identical;
only the 60 visibility resources and directory layout were added.

## Original 4x4-table measurements (PAK v3)

CUzeBox, 32 fixed views from the same position fixture and eight directions,
including a half-cell offset:

| Measurement | Previous 24x24 | With visibility |
|---|---:|---:|
| Scene setup, mean CPU cycles | 638,139.625 | 528,379.28125 |
| Rasterization, mean CPU cycles | 642,176.5 | 628,337.75 |
| Combined rendering time | 44.71 ms | 40.39 ms |

This is 9.7% less render time, or 10.7% greater rendering throughput. It is
not a whole-game FPS guarantee: AI, gameplay, pacing and scene complexity
still contribute. Every view matches the previous 24x24 framebuffer hash.
Reports are `build/render-bench/range24.json` and `pvs24.json`.

Extra level data has a loading cost: the first-level loading scope measured
7.18 seconds, versus the previous documented 6.04 seconds. The boot loading
scope measured 6.06 seconds. These are emulator observations including SD/FAT
access and video restoration; hardware and other songs may differ.

The visibility geometry test checks 40,480 corner intersections plus doorway,
dynamic-opening and source-boundary cases. Native map tests cover all 16,384
window coordinates and PVS region/bank boundaries. Audio decoder timing and
video scanout timing remain unchanged. The 180-second emulator run passed
with one complete music-loop wrap, five moving doors, and zero SPI faults or
audio underruns. All 51 SFX passed on both lanes (102 cases), including overlap.
Combat cadence, far-wall fixtures, safe display swaps, menus and death effects
also passed. The minimum untouched stack margin was 141 bytes. Physical
hardware has not been tested.

Historical v3 release payload SHA-256:
`6d6a45d5d5acbac135e69d3bf15b53fd738a59e7183cedeb68b8ce7ad5199fe2`.
PAK SHA-256:
`a545c7fd086f86d6d53514244dabc711a303376ccb5e6d5c55822310f8d3810d`.

For the finer v4 table and current release checks, see [OPTIMIZATION.md](OPTIMIZATION.md).
