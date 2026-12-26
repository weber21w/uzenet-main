# UC64 — Commodore 64 (1982) Emulator for Uzebox + UzeNet Coprocessor

100% client-side Commodore 64 emulator running entirely on generic UzeNet Coprocessor primitives (zero C64 firmware hardcoding):

- **CPU**: `COPROC_CPU_6502` (6510-compatible @ 1.022727 MHz NTSC, 17,045 cyc/frame)
- **RAM**: Up to 44 KiB usable RAM (`$0000-$9FFF` + `$C000-$CFFF`) on 64 KiB arena (Web/ESP32), with automatic 16 KiB (`$0000-$3FFF`) fallback on 80 KiB ESP8266
- **VIC-II (`$D000-$D3FF`)**:
  - Authentic 16-color C64 Pepto palette at 160x200 active + 8px live `$D020` border strip
  - 40x25 Standard Text (Uppercase/Graphics & Lowercase/Uppercase PETSCII + custom RAM charsets), Multicolor Text (exact 1:1 160x200), Extended Background Color Mode (ECM), Hi-Res Bitmap, Multicolor Bitmap (exact 1:1 160x200)
  - All 8 hardware sprites with Multicolor, X/Y expansion, and hardware sprite-sprite collisions (`$D01E`)
  - Live raster counter (`$D011`/`$D012`) and raster IRQs (`$D019`/`$D01A`)
- **SID 6581/8580 (`$D400-$D7FF`)**:
  - Mapped to 3 native generic APU voices (`COPROC_APU_SRC_SID_COMBO` combined waveforms, variable pulse width, 23-bit LFSR noise, linear-A / exponential-D/R `ADSR_EXP`, Hard Sync, Ring Mod, and resonant SVF LP/BP/HP filter) streamed at 15,734 Hz via FAST16 ADPCM4
- **CIA1 & CIA2 (`$DC00-$DDFF`)**: Full 8x8 C64 keyboard matrix, Port 2 + Port 1 joysticks, 60 Hz Timer A IRQ, and VIC-II bank select
- **ROMs & Bundled Games**:
  - Works out of the box with built-in Clean-Room Open KERNAL + BASIC V2 (`DEMO`, `PRINT`, `POKE`, `PEEK`, `SYS`, `CLS`, `HELP`)
  - Automatically loads real `KERNAL.ROM`, `BASIC.ROM`, and `CHAR.ROM` from SD card or remote `emunet` (`c64` platform) when supplied
  - Loads `.PRG` (auto-detects BASIC `SYS` stubs), `.CRT` (8K/16K CCS64/VICE cartridges), and `.BIN`/`.ROM`
  - Bundled native 6502 games: `C64STAR.PRG` (1P Cyber Starfighter) and `C64DUEL.PRG` (2P Neon Tank Duel with `[NET2P]` online lockstep!)
