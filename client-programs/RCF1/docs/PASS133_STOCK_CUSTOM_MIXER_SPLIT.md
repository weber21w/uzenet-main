# Pass 133 — stock/custom ADPCM4 mixer split

Pass 132 incorrectly tried to compensate the video shell for the RCProAm mixer extension. Hardware showed that this destroyed the stable white diagnostic raster.

Pass 133 restores the pass131 Mode23 diagnostic shell byte-for-byte and fixes the real ownership error instead:

* `soundMixerSpiRamAdpcm4Stock.s` is the pass240 MegaBomber mixer. Its `update_sound` keeps the original 224-cycle kernel ABI, original phase scheduler, and cross-scanline audio SPI transactions. Only the two existing staging bytes are exported so the private object can share them; this does not alter generated instructions.
* `soundMixerSpiRamAdpcm4Vram.s` now exports only `update_sound_rcproam`. It contains the same-line audio-finish and VRAM-prearm machinery required by the future 240-pixel SPI-VRAM raster. It no longer replaces the kernel `update_sound`.
* The stock kernel `hsync_pulse` therefore sees the exact pass240 behavior again. No 60-cycle compensation remains in the video shell.

This build intentionally keeps the pass131 128-pixel white diagnostic. The expected hardware result is a stable white rectangle with normal HSync. Once that is confirmed, reconnect the 240-pixel renderer using only `update_sound_rcproam` during its private active-video loop.
