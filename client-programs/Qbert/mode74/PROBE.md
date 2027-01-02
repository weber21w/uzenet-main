# Mode 74 rendering prototype

**Historical stock-kernel probe.** Use the playable [stock Mode 74
cartridge](README.md) for the active version. The intermediate custom kernel
and cache experiment is documented in [PROGRESS.md](PROGRESS.md).

This is a real Mode 74 native tile/sprite scanout test. It uses the stock
Uzebox Mode 74 kernel, flash background tiles and the assembly sprite blitter.
It has no graphics coprocessor, UART graphics commands, SPI framebuffer or
banded compositor.

**This is not a playable Qbert port.** It displays a fixed reference board and
two moving original character sprites. Gameplay is not running and Uzenet is
not connected. The real `QbertGame` (1,413 bytes) and `QbertNetwork` (84 bytes)
structures are reserved in SRAM to expose the memory constraints, rather than
measuring an otherwise empty graphics demo and assuming the game will fit.
The on-screen M74 label identifies the test; it is not an online game indicator.

## Build and run

From the Qbert directory:

```sh
make -C mode74 probe
python3 tools/mode74/check.py
```

Deploy **only `mode74/Qbert-mode74-probe.uze`**. The padded cartridge contains
its artwork in flash and its concatenated `dependency=` manifest. It needs no
separate runtime SD files. The probe does not need the ESP or SPI RAM.
The playable `default/Qbert.uze` and earlier `native/Qbert-native.uze` are left
unchanged.

The generated native tiles and sprite data are in `assets.bin`, with a fixed
flash placement at 0x8000. Graphics come only from the supplied original
cartridge. See `reference/graphics-source.json` for attribution and provenance.
The Mode 74 kernel is by Sandor Zsuga (Jubatian); its original source and GPL
notices are retained in the workspace's `kernel/videoMode74` implementation.

## What was measured

The test deliberately requests a redraw every two NTSC fields. It measures
about 30.04 updates/s, with approximately 1.09 ms spent copying the background
map and blitting both characters. **This is a capped graphics-test update
rate, not measured Qbert gameplay FPS or maximum achievable performance.**
It cannot be compared directly with the current game's 24–25 fps benchmark.

All 128×128 logical pixels and all 16 palette entries are retained. The
hardware surface is 144 pixels wide, adding eight blank pixels at each side.
The row selector displays all 128 logical rows over 180 physical lines,
repeating 52 rows; it does not discard any source rows. This compensates for
the mode's different pixel clock. Sprite transparency, blue recolouring and
opaque black details are preserved.

The final captured scene's complete 8,192 packed pixel bytes are checked
against `reference-background.bin` from the firmware renderer (saved before
tile packing), with sprite pixels independently assembled from the original
graphics bank. The benchmark moves the sprites
through different horizontal alignments. It uses at most 18 of 24 writable
tiles. The local emulator also checks UART/SPI diagnostics and 201 scanlines
at exactly 1,820 cycles each. Hardware testing remains outstanding.

The ordinary data/BSS allocation is 1,924 bytes. Fixed-address workspaces add
288 bytes of VRAM, 768 bytes of RAM tiles, 256 bytes of palette and a 16-byte
video stack: 3,252 reserved bytes in total. The main stack has a separate
496-byte safe region. Mode 74 intentionally uses the stack pointer as a VRAM
read pointer during scanout, so the emulator's raw minimum SP is not a main
stack high-water measurement. These figures are for this rendering probe,
not a completed game integration.

## Full-game blocker

The full renderer's existing 4,095-frame workload was also studied. With a
frequency-trained dictionary of 512 background patterns, some complete frames
still need 86 distinct writable patterns. Training on complete images instead
of backgrounds reduces that maximum only to 85. Even after palette
normalization and fine-camera alignment, a 512-pattern dictionary still needs
up to 73. These are optimistic counts: they assume global access to the whole
dictionary and deduplicate identical RAM patterns. Stock Mode 74 selects only
three 64-tile ROM banks per tile row, and its normal sprite allocator does not
deduplicate separate writable tiles.

Larger dictionaries help: 768 patterns with both normalizations bring this
particular workload's maximum down to 59 writable patterns. However, those
pixels alone need 1,888 SRAM bytes and the dictionary needs 24,576 flash bytes.
With the current game state and the other display/network workspaces, that
straightforward configuration does not fit. Animated cube colours, reveal
wipes, particles, HUD text and camera phases must all be handled; silently
letting the stock allocator drop sprite portions would reduce graphics quality.

This rejects the simple cached-tile conversion at the current memory
footprint. It does not prove that every Mode 74 design is impossible. A full
port still needs a more compact background/transition representation and a
new SRAM layout, followed by real gameplay and Uzenet integration. The probe
has not solved those tasks or established 30 fps for the full game.

## Reports and reproduction

- `verification/mode74/results.json`: actual AVR probe measurements and checks.
- `verification/mode74/native-sprites.png`: direct emulator screenshot.
- `verification/mode74-assets.json`: source scene and asset hash.
- `verification/mode74-capacity-study.json`: board/full-image working sets.
- `verification/mode74-dictionary-study.json`: full-image dictionaries and
  lossless palette/camera normalization cases.
- `verification/mode74-comparison.json`: consolidated status and baseline links.

The temporary 64 MiB capture files are disposable. Regenerate the reference
workload and the assets with:

```sh
python3 tools/mode74/capture.py
python3 tools/mode74/study.py
python3 tools/mode74/ideal_dictionary.py
python3 tools/mode74/assets.py
make -C mode74
python3 tools/mode74/check.py
```

The dictionary study uses NumPy. The initial capacity study uses only Python's
standard library. All sources and tests operate on the same bounded game
object pools as the current cartridge. The full-image tests are workload
inputs; they do not mean that all 4,095 scenes have been ported to Mode 74.
