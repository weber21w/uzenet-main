# Pass 65 - EX mixer startup guard

The Pass 64 size/audio recovery restored the smaller frame-bank EX ADPCM path,
but it also enabled the custom mixer immediately at boot. On hardware this can
lock during the first Uzebox-logo fall, before SD/SPI resources or ADPCM
playback are active.

This pass keeps the EX custom mixer disabled during the silent boot/logo and
credits section. The mixer is enabled only after an ADPCM stream has been
started and one inactive bank has been primed with valid silence/audio.

Changes:

- `TorCustomMixerInit()` initializes buffers and pointer state but leaves
  `sound_enabled` clear.
- Added tiny `TorCustomMixerDisable()` / `TorCustomMixerEnable()` helpers.
- `LoadSpiRamSong()` disables output, clears banks, starts ADPCM, primes one
  bank, then enables output.
- The D3THADD3R intro audio uses the same prime-before-enable sequence.
- `TorQuietExMixerNow()` disables output while clearing/stopping audio.

This keeps the early boot animation off the custom audio path and avoids output
of unprimed or stale mix-bank data.
