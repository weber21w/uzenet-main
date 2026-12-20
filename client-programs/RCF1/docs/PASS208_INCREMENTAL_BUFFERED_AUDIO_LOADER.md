# Pass 208 - incremental buffered-audio loader

Pass 207 compiled after the `mix_pos` ABI fix, but hardware stayed/crashed on
brown diagnostic `0x1c`, which is the stage immediately around the synchronous
`M18AudioLoadFromSelf()` call.  Pass 208 keeps the Pass-205 video/compositor and
Pass-206 buffered decoder unchanged, but restores the bounded loader scheduling
that previously reached gameplay on hardware.

`M18AudioLoadBegin()` initializes/mounts FAT, checks the 4 MiB SPI RAM, opens
`RCPROAM.UZE`, and seeks past the fixed 121-sector UZE record.  The main loop
then calls `M18AudioLoadStep()` only after a fresh VSync; each step copies at
most 16 sectors (8 KiB).  The visible mode stays in its SPI-free diagnostic
state throughout loading.

Diagnostic stages:
- 0x1c: SD/FAT initialization
- 0x03: SPI RAM size accepted
- 0xfc: locate/open RCPROAM.UZE
- 0xa8: seek to appended audio
- 0xe3/0x6d: alternating bulk-copy frames
- 0xff: verify header/tail in SPI RAM
- 0x24: load complete
- 0xe1..0xe5: terminal loader error codes

No changes are made to the 8-bpp four-car path, 36 RAM tiles, camera raster,
PCM ring, ADPCM decoder, or music/SFX package.
