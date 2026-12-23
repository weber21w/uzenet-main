# UColeco — ColecoVision Emulator for Uzebox + UzeNet Coprocessor

Full-speed **ColecoVision (1982)** emulator running on the Uzebox + UzeNet Coprocessor (`AT+COPROC`):

- **CPU**: Zilog Z80A @ 3.579545 MHz (`COPROC_CPU_Z80`) with native Z80 I/O port hooks (`COPROC_IO_HOOK_FLAG_Z80_IO`), 60 Hz cycle-accurate VBlank timer (`59,659` T-states/frame), and NMI (`$0066`) delivery.
- **Video**: Native coprocessor GPU TMS9918A renderer (`COPROC_FB_OP_TMS9918`) outputting into a **160×192 16-color packed 4bpp** framebuffer (`COPROC_FB_FLAG_PACKED_4BPP`) — all 4 TMS9918A video modes (Graphics I, Graphics II, Multicolor, Text) + 32 hardware sprites (8×8, 16×16, 2× magnification, early clock, 4/line limit, collision & 5th-sprite flags) — streamed via `DIRTY_RLE` at 1,789,772 bps into a custom **160×208 16-color 4bpp SPI-RAM video mode** (`videoModeColeco`, exact 1,820 clocks/scanline).
- **Audio**: Texas Instruments **SN76489 4-channel PSG** (3× square-wave tone channels + 1× periodic/white LFSR noise channel) synthesized on the coprocessor APU (`COPROC_APU_SRC_PULSE` + `COPROC_APU_SRC_LFSR`) at 15,734 Hz and streamed via `FAST16` 4-bit ADPCM into UNOS double-buffered HSync PCM audio.
- **BIOS & Cartridges**: Auto-loads user-supplied `COLECO.ROM` from SD if present, with a built-in clean-room OS7 BIOS fallback (including VDP/VRAM helpers, controller poller, ASCII font, and OS7 sound driver). Includes a 16-color SD Cartridge Browser for `.ROM` / `.COL` files, with **War (2014)** (`WAR2014.ROM`, homebrew) bundled into `UColeco-web.uze` via `UZFILES1`.

## Controls

| Input | SNES Gamepad | PS/2 Keyboard |
|---|---|---|
| Coleco Joystick | D-Pad | Arrow Keys / WASD |
| Left Fire | `A` | `Z` / `Space` |
| Right Fire | `B` | `X` |
| Keypad `1`, `2`, `3` | `START`, `X`, `Y` | `1`–`9`, `0` |
| Keypad `*`, `#` | `L`, `R` | `-` (`*`), `=` (`#`) |
| SD Cartridge Browser | `SELECT` | `Tab` / `F12` |
