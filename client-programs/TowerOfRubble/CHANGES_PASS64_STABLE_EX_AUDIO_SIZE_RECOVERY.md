# Pass 64: stable EX audio and size recovery

Hardware testing reported that the experimental scanline SPI-RAM ADPCM backend
made EX audio corrupted/unrecognizable and that `TOWRUBEX.uze` was about 220
bytes over the `.uze` size limit.

This pass backs EX out to the smaller, previously recognizable frame-bank ADPCM
path while preserving the title-cache and UzeNet work from the recent passes.

## Changed

- EX now links `customMixer/soundMixerCustom.s` again instead of
  `customMixer/soundMixerSpiRamAdpcm.s`.
- EX now uses the smaller generated Mode 3 path plus `mode3Ex/tor_spiram_restore.c`
  again, restoring the SPI-backed background restore list.
- `TowerOfRubble.c` no longer depends on the scanline mixer's private SPI gate
  or public pause/resume wrappers.
- `TorWaitVsync()` again performs the stable EX sequence:
  1. process sprites while the main program is stopped;
  2. wait one rendered frame;
  3. restore Mode 3 background from SPI RAM;
  4. refill the inactive ADPCM bank;
  5. service UzeNet.
- Menu SFX uses the stable direct `TorAdpcmSfxStart()` path again.
- The shared quiet helper still stops ADPCM and clears both mixer banks before
  blocking cache loads or bootloader handoff.

## Preserved

- Pass 60 title/level cache-load silence before blocking SD/SPI copies.
- Pass 61 BASE-safe attract timeout guard.
- Pass 62 cold title preload skip.
- Pass 63 compile fix in spirit: Tower no longer reaches into
  `spiram_adpcm_spi_enabled`; that scanline-specific symbol is not used by the
  default EX build at all.

## Notes

The experimental scanline mixer files are retained as reference material, but
they are no longer linked by `make ex`.
