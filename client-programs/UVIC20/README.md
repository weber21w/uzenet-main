# UVIC20 — Commodore VIC-20 (1980) Emulator for Uzebox + UzeNet Coprocessor

100% client-side Commodore VIC-20 emulator running entirely on existing generic UzeNet Coprocessor primitives:

- **CPU**: `COPROC_CPU_6502` @ 1.022727 MHz NTSC (`17,045` cyc/frame)
- **RAM Expansions**: Selectable **Unexpanded (3.5K)**, **+3K**, **+8K**, and **+24K** (`$0000-$7FFF`) — auto-selected from `.PRG` load addresses (`$1001`, `$0401`, `$1201`) or toggled with `Y` in the SD browser!
- **VIC-I 6560 (`$9000-$900F`) + Color RAM (`$9400-$97FF`)**:
  - Authentic 16-color VIC-20 palette (8 vibrant primary + 8 pastel colors)
  - Crisp **22×23 characters at 7×8 pixels (`154×184`)** centered in `160×200` with a **live 4-sided `$900F` border**
  - Upper/Lower PETSCII ROM + custom RAM charsets (`$1000..$1C00`), 8×16 tall character mode, Multicolor chars (Color RAM bit 3), and Reverse screen bit (`$900F` bit 3)
- **4-Channel VIC-I Sound (`$900A-$900E`)**: Bass, Alto, Soprano square waves + 15-bit LFSR White Noise + 4-bit master volume on 4 native generic APU voices @ 15,734 Hz FAST16 ADPCM4
- **Dual VIA 6522 (`$9110` / `$9120`)**: Authentic split-VIA P1 joystick, User-Port P2 joystick (for 2P `[NET2P]` games!), full 8×8 VIC-20 keyboard matrix, and 60 Hz Timer 1 IRQ
- **ROMs & Bundled Games**:
  - Works out of the box with built-in Clean-Room Open KERNAL + BASIC V2 (`DEMO`, `PRINT`, `POKE`, `PEEK`, `SYS`, `CLS`, `HELP`)
  - Auto-loads real `KERNAL.ROM`, `BASIC.ROM`, and `CHAR.ROM` from SD or remote `emunet` (`vic20` platform)
  - Loads `.PRG` and 4K/8K `.A0`/`.CRT`/`.BIN`/`.ROM` cartridges (`A0CBM` autostart)
  - Bundled native 6502 games: `VICINV.PRG` (1P VIC Invaders) and `VICTRON.PRG` (2P VIC Lightcycles with `[NET2P]` online lockstep!)
