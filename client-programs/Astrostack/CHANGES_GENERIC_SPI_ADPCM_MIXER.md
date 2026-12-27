# Generic SPI-RAM ADPCM mixer / dispatch link fix

- Renamed the scanline mixer from `soundMixerCustom.s` to the reusable
  `customMixer/soundMixerSpiRamAdpcm.s`.
- Renamed mixer-private macros/labels/state from `ASTRO_*` / `astro_*` to
  `SPIRAM_ADPCM_*` / `spiram_adpcm_*`. Astro-specific SD/resource control
  remains in `audioEx/astro_ex_audio.c`.
- Moved the generated ADPCM LUT under `customMixer/generated/` and renamed its
  exported symbol to `spiram_adpcm_lut`.
- Added `customMixer/spiRamAdpcmMixer.h` with generic scanline epoch and
  foreground SPI-window helpers. `astro_ex_audio.h` retains compatibility
  aliases for the earlier AstroEx helper names.
- Fixed AVR linker `R_AVR_13_PCREL` overflow from the 16-entry phase table.
  Entries are now absolute `JMP`, not range-limited `RJMP`.
- Timing stays unchanged at 224 normal-HSync cycles: the two-word table needs
  an `LSL` to double its word index (1 cycle), and absolute `JMP` is one cycle
  slower than `RJMP`; together they replace the former two-cycle padding
  branch exactly.
- `AUDIO_OUT_HSYNC_CYCLES=224` and `AUDIO_OUT_VSYNC_CYCLES=82` remain valid.
