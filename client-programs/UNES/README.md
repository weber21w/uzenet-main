# UNES — Nintendo Entertainment System (NES / Famicom) Emulator for Uzebox + UzeNet Coprocessor

Full-speed **NES / Famicom (1983)** emulator built 100% on generic UzeNet Coprocessor primitives (`AT+COPROC`):

- **CPU**: MOS 6502 / Ricoh 2A03 @ 1.789773 MHz NTSC (`COPROC_CPU_6502`, 29,780 cycles/frame), 2 KiB internal Work RAM (`$0000–$07FF`), 8 KiB Cart PRG-RAM (`$6000–$7FFF`), and VBlank NMI (`$FFFA`).
- **Mappers (iNES `.NES` Header Parser)**:
  - **Mapper 0 (NROM-128 / NROM-256)**: 16/32 KiB PRG-ROM + 8 KiB CHR-ROM.
  - **Mapper 2 (UxROM / UNROM)**: Up to 256 KiB switchable 16 KiB PRG-ROM banks (`$8000–$BFFF`) + fixed last bank (`$C000–$FFFF`) + 8 KiB CHR-RAM.
  - **Mapper 7 (AxROM)**: Up to 256 KiB switchable 32 KiB PRG-ROM banks + 8 KiB CHR-RAM.
  - **Mapper 3 (CNROM)**: 16/32 KiB PRG-ROM + 8 KiB CHR-ROM.
- **Video (Ricoh 2C02 PPU)**:
  - 256×200 active window (`Y=16..215`, cropping NTSC overscan) scaled 8:5 into `160×200` 4bpp in 25 × 8-line strips with per-strip dirty hashing.
  - 2 KiB Nametable VRAM (Horizontal, Vertical, or 1-Screen mirroring), 8 KiB CHR pattern tables, 64 sprites (8×8 & 8×16, H/V flip, BG priority, 8/line, **real Sprite-0 Hit** mid-frame for split-screen HUDs!), OAM DMA (`$4014`), and dynamic 32->16 2C02 64-color palette synced atomically via FB meta row 200.
- **Audio (Ricoh 2A03 4-Ch APU)**:
  - Pulse 1 & Pulse 2 (authentic 12.5% / 25% / 50% / 75% duty cycles, length counter & envelope), Triangle wave, and 15-bit LFSR Noise (long white & short metallic modes) synthesized on 4 native APU voices at 15,734 Hz via `FAST16` ADPCM.
- **Bundled Demos**: Built-in Open NES Test Cart + `NESJUMP.NES` (1P scrolling platformer with Sprite-0 HUD split & 4-ch chiptune) + `NESDUEL.NES` (2P arena for `[NET2P]`).

## Controls

| NES Input | SNES Gamepad | PS/2 Keyboard |
|---|---|---|
| D-Pad | D-Pad | Arrow Keys / WASD |
| A | `A` or `X` | `X` / `Space` |
| B | `B` or `Y` | `Z` / `Shift` |
| START | `START` | `Enter` |
| SELECT | `L` / `R` | `Right Shift` / `Backspace` |
| Browser Menu | `SELECT` | `Tab` / `F12` |
