# UApple2 — Apple II / II+ Emulator for Uzebox + UzeNet Coprocessor

A full Apple II / II+ (1977–1979) emulator running **100% on generic UzeNet Coprocessor primitives with zero Apple II firmware hardcoding**:

- **CPU**: MOS 6502 @ `1.022727 MHz` (`17,050` cycles/frame) via generic `COPROC_CPU_6502` + `COPROC_CMD_CPU_MEM_MAP` (48 KiB RAM on 64 KiB hosts / 16 KiB RAM on ESP8266 + 12 KiB System ROM at `$D000–$FFFF`).
- **Soft Switches & Video (`apple2_io_vm.c`, `vmcc` `IO_HOOK_VM` on `$C000–$CFFF`)**:
  - **Keyboard (`$C000`/`$C010`)**: Full PS/2 Set-2 keyboard → Apple II ASCII + SNES Joypad fallback.
  - **1-Bit Speaker (`$C030`)**: Cycle-accurate toggle stream via `COPROC_APU_W_PIN_EDGE` @ `1,022,727 Hz` → `15,734 Hz` FAST16 ADPCM4 → HSync double-buffered PCM.
  - **Game I/O (`$C061–$C067`, `$C070`)**: P1/P2 Paddle buttons (`PB0..PB2`) + cycle-accurate 558 analog paddle timers (`PADDL0..3`).
  - **Display Modes (`$C050–$C057`)**:
    - **40×24 Text** (`160×192` exact fit! Inverse / Flashing / Normal, switchable Green / White / Amber CRT via `L`/`R`).
    - **40×48 Lo-Res Graphics** (and **40×40 Mixed + 4 text lines**) with all 16 authentic Apple II NTSC colors.
    - **280×192 Hi-Res Graphics** (and **Mixed + 4 text lines**) rendered at authentic **140×192 6-Color NTSC Artifact** (Black, Violet, Green, Medium Blue, Orange, White) centered in `160×192` (or monochrome via `L`/`R`).
- **ROMs & Bundled Clean-Room Software**:
  - Auto-loads real **`APPLE2.ROM`** (12 KiB `$D000–$FFFF`, Applesoft BASIC + Autostart Monitor) from SD card **or automatically from `uzenet-emunet`** (`<rom_dir>/apple2/` or `<rom_dir>/apple2/sys/`).
  - Built-in **4 KiB Clean-Room Open Apple II Monitor + Mini-Applesoft ROM** (`<APPLE II BASIC>` in `[SD]` tab) with `]` prompt (`HELP`, `HOME`, `PRINT`, `GR`, `HGR`, `TEXT`, `COLOR=`, `PLOT`, `HCOLOR=`, `HPLOT`, `BEEP`, `DEMO`, `CALL -151` Monitor) and standard Monitor vectors (`COUT`, `RDKEY`, `HOME`, `WAIT`, `BELL`, `PLOT`, `SETCOL`, `CLRSC`, `PREAD`).
  - `default/A2BREAK.A2` — 1P Apple II Lo-Res 16-Color Brick Breaker (Mixed mode + `$C030` speaker SFX).
  - `default/A2STAR.A2` — 1P/2P Hi-Res 6-Color Space Duel (Mixed mode + `$C030` speaker SFX + 2P UzeNet netplay).
- **Networking (`[SD]` / `[PUBLIC]` / `[NET2P]`)**:
  - Connects to `uzenet-emunet` on platform `"apple2"` for Public `.A2`/`.BIN` catalog downloads, automatic `APPLE2.ROM` system ROM sync, 2P lockstep netplay, and Host→Client CRC32-verified program transfer.

## Controls
- **SNES Joypad P1 / P2**: D-Pad = Apple II Paddle 0/1 (X/Y) + arrow keys, `A`/`B` = Paddle Button 0 (`PB0`) / Space, `X`/`Y` = Paddle Button 1 (`PB1`), `L`/`R` = Cycle CRT Phosphor (Green / White / Amber / Hi-Res Mono), `SELECT` = Program / BASIC / Net Browser.
- **PS/2 / Web Keyboard**: Full Apple II ASCII keyboard (`A-Z`, `0-9`, symbols, `Enter`, `Space`, `Backspace`, `Arrows`, `Esc`, `Ctrl-C`), `F12`/`Tab` = Browser Menu.

## Build
```sh
make -C default
```
