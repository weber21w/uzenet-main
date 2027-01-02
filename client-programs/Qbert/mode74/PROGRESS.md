# Native Mode 74 work in progress

**Historical custom-kernel experiment, superseded by the playable
[stock Mode 74 build](README.md).** The component measurements below describe
this earlier investigation, not the active cartridge.

The new native scanline path and incremental board cache are implemented and
tested. **This experiment is not a playable native port.** The legacy
`default/Qbert.uze` ESP graphics backend is unchanged.

The new scanline path is a custom Mode 74-inspired kernel, rather than the
stock Mode 74 implementation used by the earlier probe. It addresses flash
and RAM tiles with 16-bit pointers, removing the stock three-bank restriction.
It displays every original 128×128 pixel, all 16 colours, and all eight fine
camera offsets on both axes. The 128 source rows occupy 224 physical lines.
Pixels take exactly nine CPU clocks. No ESP graphics commands, SPI framebuffer
scanout or graphics readback are used by this kernel.

## Implemented components

- `CompactGame.c/.h` retain mutable state only for the at most 67 real cubes,
  with one void sentinel. This saves 188 SRAM bytes, reducing the bounded AVR
  game structure from 1,413 to 1,225 bytes. Immutable geometry and indexes stay
  in flash. Shared packed row ranks use 1,740 flash bytes, versus 4,212 for the
  original dense forward/reverse indexes.
- `BoardRaster.c` builds an exact eight-by-eight semantic tile in a 32-byte
  scratch buffer. Painter-ordered column indexes in flash avoid scanning every
  potential cube. Semantic roles preserve cube transitions independently of
  RGB values, including duplicate palette colours and opaque black details.
- `BoardCache.c` keeps a 17×17 toroidal tile cache in external SPI RAM. Its
  control state is 53 AVR SRAM bytes; external storage is 9,504 bytes including
  the state snapshot. Camera shifts retain overlapping cells. Newly exposed
  cells reuse completed blank cells when both old and new areas are provably
  empty. Dirty-byte scanning avoids work on unchanged cells. Accurate
  `QbertPlatformTileChanged` notifications allow unchanged snapshots to be
  skipped; the unconditional snapshot API is also retained.
- `NativeScanout.S` displays packed semantic flash tiles, packed full-colour
  RAM tiles and expanded full-colour flash tiles. Unused palette row/column 4
  provide independent foreground colour lookup without another palette page.
  Partial edge tiles preserve the exact 128-pixel viewport during fine scroll.

## Verification and measured limits

The compact simulation matches all canonical state bytes across 57,900 ticks
and 16,000 redraws. The board rasterizer is checked against the firmware across
4,095 frames and 1,048,320 cells. The incremental cache passes those frames and
1,230 additional camera/partial-rebuild cases, comparing 1,547,595 cells.

The actual AVR scanout test checks every emitted cycle for all 64 fine-camera
phases: 49,545,216 RGB bytes. Every source pixel occupies exactly nine clocks.
The emulator checks 224 scanlines at 1,820 clocks and reports no missed native
scanline deadlines or enabled UART/SPI diagnostics.

The live AVR cache benchmark runs **two real simulation ticks plus background
cache preparation/rebuild**, while the video ISR continuously displays a held
reference fixture. It is not a full-game FPS benchmark. Dynamic foreground
rendering, controller sampling and Uzenet traffic are absent. The fixture's
captured `NET1` text is part of its reference pixels, not an active connection.

See `verification/mode74-cache-avr/results.json` for current component rates,
work times and rebuild counts. The ordinary-camera case reaches approximately
30 component updates/s. Camera stress still includes missed two-field budgets
and complete level rebuilds, so its aggregate rate remains below 30. A full
289-cell rebuild takes approximately 250 ms with video running. Typical
unchanged work is approximately 1.1 ms; camera-stress median work is about
18.3 ms in the recorded workload. Those medians do not describe the worst case.

The cache benchmark reserves 32 RAM tiles and uses 3,680 SRAM bytes, including
the real game, flash-string copies, cache scratch and the display workspaces.
Its observed minimum stack pointer is 123 bytes above the end of BSS. This is
not a complete memory budget for the foreground renderer and Uzenet. The
shader-only fixture reserves 40 tiles and a 1,225-byte game placeholder; it
uses 3,416 SRAM bytes and runs no game simulation.

## Still required for the playable port

1. Connect the mutable background cache to the displayed VRAM/flash dictionary,
   handle dictionary misses exactly, and build the foreground tile allocator,
   blitter and occlusion path. The current displayed scene is a fixed fixture.
2. Fit the complete renderer, immutable art, game state and network buffers in
   the actual RAM/flash budget. No allocator may silently drop pixels.
3. Spread large level/camera rebuilds across the reveal transition, then measure
   complete scenes with creatures, particles, HUD, menus and both controllers.
4. Integrate the existing ESP Uzenet co-op transport with the new kernel's UART
   service, then verify two consoles, synchronization and full-game 30 fps.
5. Test on physical Uzebox hardware.

## Reproduce

From the Qbert directory:

```sh
python3 tools/mode74/compact.py
python3 tools/mode74/board_assets.py
python3 tools/mode74/scanout.py
make -C mode74 -f NativeTest.mk all cache-bench
python3 tools/mode74/check_compact.py
python3 tools/mode74/check_board.py
python3 tools/mode74/check_cache.py
python3 tools/mode74/check_scanout.py
python3 tools/mode74/check_cache_avr.py
```

The emulator checks use the local `build/emulator-current` tool. Raster/cache
reference checks also use the existing local firmware source in
`build/uzenet-current`. The native fixture artwork is already generated in
`native-test.bin`; regenerate it with `tools/mode74/scanout_assets.py` after
creating the reference capture corpus.

Each experiment is independently packaged as **one padded `.uze`**, including
its flash artwork and concatenated `dependency=` manifest. The shader fixture
is `Qbert-mode74-native-test.uze` and the component benchmark is
`Qbert-mode74-cache-bench.uze`. Neither requires a separate runtime SD data
file. They are test cartridges, not replacements for the playable game.

The older [stock Mode 74 probe](PROBE.md) and its reports remain available as
the initial feasibility measurements.
