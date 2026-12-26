# USMS — Sega Master System / Game Gear / SG-1000 Emulator for Uzebox + UzeNet Coprocessor

Full-speed **Sega Master System (1985)**, **Game Gear (1990)**, and **SG-1000 (1983)** emulator built 100% on generic UzeNet Coprocessor primitives (`AT+COPROC`):

- **CPU**: Zilog Z80A @ 3.579545 MHz (`COPROC_CPU_Z80`), 59,659 T-states/frame (262 lines × 228 cyc), native Z80 I/O port hooks (`COPROC_IO_HOOK_FLAG_Z80_IO`), VBlank IRQ + HBlank Line Counter IRQ (`R10`), and Pause NMI (`$0066`).
- **Memory & Sega Mapper**: 8 KiB Work RAM (`$C000–$DFFF`, mirrored `$E000–$FFFF`) + declarative hardware Sega Mapper (`$FFFD`/`$FFFE`/`$FFFF` -> three 16 KiB ROM banks) paging `.SMS` / `.GG` cartridges up to **512 KiB** straight from the ESP8266 4 MB flash cache.
- **Video**:
  - **SMS Mode 4**: 4bpp planar 8×8 tiles, 16-bit nametable (9-bit tile index, H/V flip, palette select, BG priority), smooth H/V scroll + top-row/right-column scroll locks, 64 sprites (8×8 or 8×16, 8/line, collision/overflow), dynamic 32→16 CRAM RGB222 palette mapping into Uzebox `BBGGGRRR` every frame, 8:5 scaled into `160×192`.
  - **Game Gear (`.GG`)**: Native **1:1 pixel-perfect `160×144`** viewport centered in `160×192` with 12-bit RGB444 CRAM -> `BBGGGRRR` dynamic palette and Port `$00` Start button.
  - **SG-1000 (`.SG`) / Legacy VDP Modes**: Automatic fallback to native `COPROC_FB_OP_TMS9918` renderer.
- **Audio**: Texas Instruments **SN76489** 4-channel PSG (`$7F`: 3× square wave + 1× periodic/white 16-bit LFSR noise) synthesized on the coprocessor APU at 15,734 Hz and streamed via `FAST16` ADPCM.
- **BIOS & Demos**: Optional real `BIOS.SMS` auto-synced from SD or `emunet` (`sms/` or `sms/sys/`), plus built-in open SMS BIOS splash and two bundled native Z80 Mode 4 `.SMS` games (`SMSRUN.SMS` 1P scrolling action + `SMSDUEL.SMS` 2P arena for `[NET2P]`).

## Controls

| Input | SNES Gamepad | PS/2 Keyboard |
|---|---|---|
| D-Pad | D-Pad | Arrow Keys / WASD |
| Button 1 | `B` or `Y` | `Z` / `Space` |
| Button 2 | `A` or `X` | `X` / `Enter` |
| SMS Pause (NMI) / GG Start | `START` | `P` / `Return` |
| Browser Menu | `SELECT` | `Tab` / `F12` |
