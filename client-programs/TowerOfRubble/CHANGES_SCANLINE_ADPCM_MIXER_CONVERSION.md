# Generic scanline SPI-RAM ADPCM conversion

Tower of Rubble EX now uses the same generic scanline SPI-RAM ADPCM backend
validated on Astro Stack.

- `SOUND_MIXER=MIXER_TYPE_CUSTOM` with explicit 224-cycle HSync and 82-cycle
  VSYNC/pre-post-EQ timing.
- Four persistent compressed queue bytes total: two music + two SFX.
- Correct linked-address ADPCM page lookup (the hardware-tested Astro fix).
- Full 24-bit music loop-start retention; Tower's historical 100-packed-byte
  gameplay-music skip now also becomes the loop rewind address.
- SFX first pairs are cached, so runtime SFX triggers perform no foreground
  SPI transaction.
- GPIOR2 exposes the generic 4-bit scanline epoch / SPI-window helper API.
- Stock Mode 3 SRAM restore list is restored; the old SPI-RAM restore path is
  removed. The 524-byte VSYNC mix buffer removal pays for the 93-byte restore
  list with substantial SRAM left over.
- UzeNet's 64-byte spill queue is moved from SPI RAM to internal SRAM.
- D3thAdd3r intro frames render from flash while intro audio streams, avoiding
  foreground graphics SPI contention.
- PCM resources are padded to eight samples before 2-bit packing so every
  stream contains complete two-byte refill pairs.

The EX scanline mixer is intended to be the sole SPI-RAM owner during normal
active playback. Long SD/SPI resource loads stop/suspend playback first.
