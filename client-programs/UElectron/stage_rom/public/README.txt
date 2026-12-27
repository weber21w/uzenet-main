# UElectron — Acorn Electron (1983) Emulator for Uzebox + UzeNet Coprocessor

Full-speed **Acorn Electron (1983)** emulator running 100% on generic UzeNet Coprocessor primitives (`COPROC_CPU_6502`, `COPROC_IO_HOOK_VM`, `FB_OP_SPRITE`, and 4-voice generic APU) with zero Electron firmware hardcoding and zero flash wear.

## Authentic Hardware Emulated
- **CPU:** MOS 6502A @ **2.00 MHz** (`40,000` cycles/frame @ 50 Hz PAL) with full **32 KiB Acorn Electron RAM** (`$0000–$7FFF`)
- **Custom Acorn Electron ULA (`$FE00–$FE0F`):**
  - Interrupt controller (`$FE00` / `$FE05`): 50 Hz Display End IRQ, 100 Hz RTC IRQ, Sideways ROM paging
  - Hardware screen start address (`$FE02–$FE03`) with authentic wrap-around scrolling
  - All 7 Acorn Electron video modes (`MODE 0..6`), including **1:1 pixel-perfect MODE 2 (`160×192`, 8 RGB + 1 Hz flashing colors)** and **MODE 5 (`160×192`, 4 colors)**
  - Exact 8-register inverted-bit Acorn Electron ULA palette (`$FE08–$FE0F`)
  - Authentic ULA sound generator (`$FE06` divider `62,500/(N+1)` Hz + `$FE07` mode/sound gate) plus optional Plus-Sound 3-voice expansion (`$FE10–$FE15`) streamed at 15,734 Hz `FAST16` ADPCM4
- **MOS ROM:** Auto-loads real 16 KiB `ELKOS.ROM` / `OS100.ROM` from SD card, else boots our Clean-Room Open Acorn Electron MOS 1.00 & Interactive MODE 2 BASIC

## Built-In Games & Modes (Zero SD Card Required!)
- **`*CHUCKIE ELK`** — 1983 MODE 2 8-color girder/ladder/egg platformer with patrolling hens & grain piles
- **`*ELK HOPPER`** — 1983 Acornsoft-style MODE 2 Frogger with 4 traffic lanes, river logs & home bays
- **`*ZALAGA ELK`** — 1983 MODE 2 Galaga-style alien fleet shooter with 2P co-op & UzeNet Lockstep Netplay
- **`<ELECTRON BASIC>`** — Acorn Electron 32K Open MOS 1.00 + Interactive MODE 2 BASIC with PS/2 keyboard & ULA sound demo
- **SD / UzeNet:** Loads `.ELK` and `.BIN` programs from SD card, plus `[PUBLIC]` downloads and `[NET2P]` 2-player lockstep netplay on UzeNet platform `"electron"`

## Controls
- **D-Pad:** Move / Climb / Steer
- **A / B:** Jump / Fire / ULA Beep
- **PS/2 Keyboard:** Interactive Electron BASIC typing
- **SELECT:** Open / Return to UElectron Browser Menu
