# Native rendering experiment

This prototype moves all drawing to the AVR and keeps the ESP exclusively for
Uzenet. It preserves the original 128×128 image, all 16 colours, sprite masks,
transparency, depth order, transitions, camera positions and both players.
It is a native tile/sprite **compositor using the existing SPI framebuffer
scanout**. Direct tile-map scanout has not been implemented.

The initial measurements are about 1.1 displayed fps, versus 24–25 fps in the
current ESP renderer. The 30 fps goal is not met. This build is an experiment,
not a recommended replacement for `default/Qbert.uze`.

## Build and deploy

From the Qbert directory:

```sh
make -C native
```

Deploy **only `native/Qbert-native.uze`**. All artwork and fonts are in AVR flash.
The cartridge is padded to 60 KiB and packrom's `dependency=` concatenates the
manifest into the same `.uze`; no separate SD files are required. Both online
players must use the same native prototype build. It has a separate ROM/game
identity and compatibility hash, so it does not match the ESP-rendered build.

## Why use bands?

`NativeRaster.c` interprets the existing drawing commands locally into exact
8×8 packed 4bpp tiles. A 512-byte buffer holds one eight-row band. The same
frozen scene is replayed sixteen times, clipping drawing to each band. Each
band is written to the back SPI bank and the completed image is swapped during
blanking. No drawing commands, asset uploads or framebuffer readbacks go to
the ESP. Uzenet retains the normal UART-v4 protocol at 9600 baud.

Static SRAM is 3,436 bytes, leaving 660 bytes for stack. The original game state
alone occupies 1,413 bytes. Sharing the unused repair buffers with the band
buffer avoids an additional allocation; native scanout disables the row flags
that would otherwise alias those pixels. The visible scanout timing and pixel
mapping remain unchanged.

A host study of all 4,095 reference frames evaluated a conventional 256-entry
tile map with 224 frequently used patterns in flash and 32 writable tiles.
Some frames require 97 writable patterns beyond that dictionary; the union
of adjacent frames can require 159. Their pixel storage alone would take
3,104 or 5,088 bytes, respectively. Palette normalization and camera alignment
help typical frames but still overflow the tested pools. These measurements
rule out this simple cache configuration, not every possible native kernel.
See `tools/native/analyze_tiles.py` and `verification/native-tile-working-set*.json`.

The band prototype fits and preserves quality, but repeatedly generating the
scene and rasterizing its pixels is costly. In the idle sample the first band
alone takes about 34 ms; composing/transferring the remaining bands takes about
813 ms. Bounded catch-up also falls behind, at approximately 17 simulation
updates/s. Removing the ESP graphics link by itself does not make this design
fast. A direct tile/sprite scanout kernel with a different representation of
backgrounds, palettes and sprite overlaps is still a separate, unimplemented
experiment. The measured ESP renderer remains the better option today.

## Validation and reproduction

```sh
make -C tests test-native-graphics
QBERT_DIAG_ARM=1 QBERT_STRICT_SYNC=1 python3 tools/benchmark_pacing.py --rom native/Qbert-native.uze --elf native/Qbert-native.elf --samples 12 --render-stages --output verification/native-idle.json
QBERT_DIAG_ARM=1 QBERT_STRICT_SYNC=1 python3 tools/benchmark_pacing.py --rom native/Qbert-native.uze --elf native/Qbert-native.elf --samples 12 --moving --output verification/native-moving.json
python3 tools/capture_local.py --rom native/Qbert-native.uze --elf native/Qbert-native.elf --output verification/native-local
QBERT_DIAG_ARM=1 QBERT_STRICT_SYNC=1 python3 tools/check_uzenet.py --native --rom native/Qbert-native.uze --elf native/Qbert-native.elf
python3 tools/native/compare.py
```

The host oracle compares every byte against the real firmware renderer in
4,095 scenes and 65,520 independently cleared bands, including all eleven
adventure layouts and bounded catch-up. It checks that drawing leaves the
canonical game state unchanged. The AVR emulator separately checks every byte
of the displayed 8 KiB front bank in local play and on both online consoles.
Two real local Room/Identity sessions test independent input, state agreement,
peer pause and recovery, UART/SPI diagnostics and scanline timing. The emulator
is a cycle-based test; physical hardware and WAN behavior remain unverified.

Final measurements, hashes, memory and report links are collected in
`verification/native-comparison.json`. The preserved ESP baseline reports are under
`verification/native-baseline/`; the normal production cartridge is left unchanged.

The large frame dump used for the tile study is disposable. To regenerate it
and the saved working-set measurements:

```sh
make -C tests test-graphics
build/qbert-graphics-tests build/native-study-row-results.json build/native-frames.bin build/native-meta.bin
python3 tools/native/analyze_tiles.py
python3 tools/native/analyze_tiles.py --normalize
python3 tools/native/analyze_tiles.py --normalize --align-camera
```
