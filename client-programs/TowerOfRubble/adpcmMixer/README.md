# Generic SPI-RAM scanline ADPCM mixer

`customMixer/soundMixerSpiRamAdpcm.s` is the active EX mixer. It is the same
four-byte pair-refill architecture proven in Astro Stack:

- two packed music bytes + two packed SFX bytes in SRAM;
- current packed bytes in GPIOR0/GPIOR1;
- GPIOR2 is a 4-bit scanline epoch whose low three bits drive the eight-phase
  SPI scheduler;
- fixed normal-HSync cost: 224 cycles;
- pre/post-equalization cost: 82 cycles;
- linked-address-safe precedent-scaling ADPCM LUT;
- full 24-bit loop-start rewind split across phases 4/5 with unchanged timing.

`adpcmMixer/spiram_adpcm.c` is Tower of Rubble's control/resource adapter. It
exports the generic mixer state, starts/stops streams, and caches the first pair
of the two resident menu SFX so runtime SFX triggers never touch SPI.

There is no `mix_buf[]`, `mix_pos`, `mix_bank`, or foreground inactive-bank
fill. The older `adpcmMode44.*` files remain historical experiments and are not
linked.
