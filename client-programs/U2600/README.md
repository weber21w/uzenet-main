# U2600 — Atari 2600 VCS Emulator for Uzebox + UzeNet Coprocessor

Full-speed 60 fps Atari 2600 VCS emulator for Uzebox leveraging the native `COPROC_CPU_A2600` (0x05) engine in the UzeNet Coprocessor.

## Features
- **Native Coprocessor Emulation (`COPROC_CPU_A2600`)**:
  - MOS 6507 @ 1.193 MHz (`19,912` cycles/frame, pipelined `NO_ACK`)
  - Cycle-accurate TIA scanline beam renderer (228 color clocks/line, 160x192 active display, `WSYNC`, `PF0/1/2` reflect/score/priority, `P0/P1` copies/stretch/reflect/`VDEL`, `M0/M1`, `BL`, `HMOVE`, all 15 hardware collision latches `CXM0P`..`CXPPMM`, `INPT4/5`)
  - Authentic 2-channel TIA polynomial audio (4/5/9-bit LFSR + tone dividers) streamed at 15,734 Hz via FAST16 4-bit ADPCM into UNOS double-buffered HSync PCM
  - RIOT 6532 (128 B RAM, `SWCHA`/`SWCHB`, cycle-accurate `INTIM`/`TIMINT`/`TIM1T..T1024T`)
  - Automatic cartridge bankswitching: **2K**, **4K**, **8K F8**, **16K F6** in RAM (18 KiB arena), and **32K F4** via SPI Flash (`COPROC_CPU_CFG_FLASH`)
- **Custom 160x208 16-Color 4bpp Video Mode (`videoMode2600`)**:
  - 1:1 pixel-perfect 160x192 Atari 2600 display + 16-line status HUD with authentic 16-color Atari NTSC palette
- **3-Tab Cartridge Browser + UzeNet 2-Player Netplay**:
  - `[SD]` local `.BIN` / `.A26` / `.ROM` cartridges
  - `[PUBLIC]` UzeNet public homebrew catalog (auto-opens when SD is empty)
  - `[NET2P]` 2-player lockstep rooms with automatic CRC32-verified Host→Client ROM transfer
- **Included Clean-Room Homebrews** (`tools/gen_a2600_assets.py`):
  - `GALAXY26.BIN` — 1-player racing-the-beam space shooter
  - `TANKDUEL.BIN` — 2-player *Combat*-style tank arena duel

## Controls (SNES Gamepad)
| Button | Function |
|---|---|
| D-Pad | Atari Joystick (P1 / P2) |
| A / B | Fire Button |
| START | Console **Game Reset** |
| Y | Console **Game Select** |
| L | Toggle Color / B&W Switch |
| R | Toggle Difficulty A / B |
| SELECT | Open 3-Tab Browser (`[SD]` / `[PUBLIC]` / `[NET2P]`) |
