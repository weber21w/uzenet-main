# Astrostack EX SPI-RAM audio

The original frame-buffered EX audio plan has been superseded by the implemented
scanline mixer. See `SPI_RAM_SCANLINE_MIXER_NOTES.md` and
`CHANGES_SCANLINE_SPI_MIXER_PASS.md`.

The resource layout remains unchanged: intro/title/play0/play1 share the lower
SPI-RAM music slot, while score and TOR menu cues remain resident at the top of
128 KiB SPI RAM. SD access remains transition-only.
