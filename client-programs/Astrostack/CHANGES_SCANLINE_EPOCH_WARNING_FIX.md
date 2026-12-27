# Scanline epoch / build warning fix

- GPIOR2 is now a 4-bit HSync epoch; low three bits remain the eight-phase audio scheduler.
- The dispatcher uses 16 one-word RJMP entries, the same 32-byte table size as the prior 8 two-word JMP entries.
- Dispatch timing is unchanged, so the normal-HSync mixer ABI remains exactly 224 cycles and the SYNC edge does not move.
- Added `AstroExScanlineEpoch()`, `AstroExWaitNextScanline()`, and `AstroExWaitSpiRamWindow()`.
- `AstroExWaitSpiRamWindow()` returns just after phase 1 or phase 5 closes the audio SPI transaction; the next two scheduler phases are SPI-free. Foreground SPI work must finish before the third following HSync.
- Fixed the missing `NULL` definition without adding a header dependency.
- Fixed `SetTileTable()` signedness.
- Replaced problematic repeated PSTR literals with named PROGMEM strings.
- Frames 4/5 alias frame 6's identical logo map, avoiding avr-gcc 5.4 duplicate-PROGMEM `-Wuninitialized` warnings and saving 44 flash bytes.
- The stock Mode 3 sprite-X overflow warning is intentionally untouched; it belongs in the kernel.
