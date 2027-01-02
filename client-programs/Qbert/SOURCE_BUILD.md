# Qbert NES Co-op build 3

The GitHub source package includes the stock Uzebox kernel files needed by
Mode 74 and the matching packrom source under `vendor/uzebox/`. Install GNU
make, g++, Python 3 with Pillow (Debian package `python3-pil`), avr-gcc, avr-libc and avr-binutils, then run:

```sh
bash tools/build_release.sh
```

The result is **`mode74/QBERT.UZE`**. Copy that one file to the SD root, keeping
the filename `QBERT.UZE`. Its padded application and all sound/gameplay data
are concatenated using packrom's `dependency=` support. The 128 KiB SPI RAM
caches the appended data at startup; no separate runtime data files are used.

With a separate Uzebox source installation, this also works:

```sh
make -C mode74 UZEBOX_ROOT=/absolute/path/to/uzebox-master
```

The imported NES reference cartridge is the user-supplied conversion input.
`reference/nes/source.json` records its original hash. Graphics, audio streams
and native gameplay translation can be regenerated with the scripts in
`tools/nes/`. The AVR runs native code, not an NES CPU/APU emulator.

The original audio conversion report is `verification/nes-audio/results.json`.
Original-size rendering checks are under `verification/nes-original-size/`.
The source includes the portable C tile-merger reference and its AVR assembly,
with a cross-check program under `tests/mode74_merge_avr.c`. The custom linker
layout preserves the complete canonical game while lending its middle 1 KiB
to the second graphics bank during display. Physical hardware and WAN testing
remain outstanding; paired-emulator NTSC timing and browser wall-clock timing
are separate measurements.
