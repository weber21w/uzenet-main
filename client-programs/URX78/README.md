# URX78 — 1983 Bandai RX-78 Gundam Emulator

- **CPU**: Native Zilog Z80 @ 4.09 MHz (`COPROC_CPU_Z80`)
- **Video**: 3-Plane RGB Bitmap VRAM (`$C000/$D000/$E000`, 160×184 exact 1:1 8-color RGB)
- **Audio**: Texas Instruments SN76489 PSG (Port `$FF`) -> 15.7 kHz ADPCM4 APU
- **Bundled Z80 ROMs**: `GUNDAM78.BIN`, `RXRACER.BIN`, `RXDUEL2P.BIN` (`[NET2P]`)
- **EmuNet Hub**: `rx78` (supports `.BIN`/`.ROM` up to 32 KiB)
