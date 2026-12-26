# U7800 — Atari 7800 ProSystem Emulator for Uzebox + UzeNet Coprocessor

Native **1:1 pixel-perfect `160×192`** **Atari 7800 ProSystem (1984)** emulator built 100% on generic UzeNet Coprocessor primitives (`AT+COPROC`):

- **CPU**: Sally 6502C @ 1.789773 MHz NTSC (`COPROC_CPU_6502`, 29,780 cycles/frame) with zero-overhead hardware ZP/Stack address canonicalization (`$0040-$00FF` -> `$2040-$20FF`, `$0140-$01FF` -> `$2140-$21FF`).
- **Video (MARIA GPU)**:
  - **1:1 pixel-perfect `160×192`** active display — ZERO horizontal scaling!
  - Full Display List List (`DLL`) and Display List (`DL`) engine supporting **4-byte direct headers (`160A` 4-color)**, **5-byte extended headers (`160B` 12-color 4bpp & Indirect Character/Tilemap mode via `CHBASE`)**, **320A** mode, Holey DMA (`H8`/`H16`), Kangaroo mode, and **real mid-frame DLI (Display List Interrupt NMI)**!
  - Dynamic 25->16 palette deduplication from Atari's 128-color NTSC palette into Uzebox `BBGGGRRR` synced atomically on FB meta row `192`.
- **Audio (TIA + POKEY)**:
  - Dual-channel **TIA** (`$0015–$001A`) + optional 4-channel **POKEY** (`$4000–$400F` / `$0450–$045F`) synthesized on 4 native APU voices at 15,734 Hz via `FAST16` ADPCM.
- **Cartridges & Mappers**:
  - Parses `.A78` (128-byte header with POKEY / SuperGame / Cart-RAM flags) and raw `.BIN` / `.ROM` (16 KiB, 32 KiB, 48 KiB, and **128 KiB SuperGame bankswitching** via `COPROC_CMD_CPU_BANK_MAP`).
  - Built-in Open 7800 Boot Splash + two bundled native 6502 `.A78` games: `A78SPACE.A78` (1P 160A+160B 12-color shooter with DLI!) and `A78DUEL.A78` (2P 1:1 arena for `[NET2P]`).

## Controls

| Atari 7800 Input | SNES Gamepad | PS/2 Keyboard |
|---|---|---|
| Joystick | D-Pad | Arrow Keys / WASD |
| Right Fire (Btn 1 / INPT0 & INPT4) | `A` or `X` | `X` / `Space` |
| Left Fire (Btn 2 / INPT1) | `B` or `Y` | `Z` / `Shift` |
| Console Pause | `START` | `P` / `Enter` |
| Console Select / Reset | `L` / `R` | `1` / `2` |
| Browser Menu | `SELECT` | `Tab` / `F12` |
