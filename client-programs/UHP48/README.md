# UHP-48 — HP-48G / 48GX / 48SX RPN Calculator & CHIP-8 / Super-CHIP Emulator

**UHP-48** brings the iconic **HP-48G / 48GX / 48SX** RPN graphing calculator **plus** a 100% real **CHIP-8 & Super-CHIP (`SCHIP` 128×64)** binary game engine to Uzebox + UzeNet Coprocessor (`17.6 KiB / 30 KiB` arena, `< 0.15 ms/frame`).

## Features
- **HP-48GX / 48G / 48SX Open RPN OS**: 4-level Q16.16 RPN stack (`4:`, `3:`, `2:`, `1:`), `SIN/COS/SQRT/PI/X^2/1/X/CHS/SWAP/DROP`, 2D Function Plotter with interactive crosshair trace, and `HEX` programmer base view.
- **100% Real CHIP-8 & Super-CHIP (`SCHIP` 128×64) Engine**: Runs standard `.CH8` & `.SC8` binaries unmodified (`00CN/00FB/00FC/00FD/00FE/00FF`, `DXY0` 16×16 sprites, `FX30` 8×10 big font, `FX75/FX85` RPL user flags, 60 Hz delay & sound timers).
- **4 Bundled Games**: `PONG2P.CH8` (1P/2P `[NET2P]`), `INVAD48.CH8` (*Space Invaders*), `BRKOUT48.CH8` (*Breakout*), and `SNAKE48.SC8` (128×64 Super-CHIP Hi-Res *Snake*).
- **EmuNet Hub (`hp48`) + Party Lobby v2**: Press `START` / `Tab` for `[SD]`, `[PUBLIC]`, and `[NET2P]`.
