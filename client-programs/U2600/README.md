# U2600 — Atari 2600 VCS Emulator for Uzebox + UzeNet Coprocessor

Full-speed 60 fps Atari 2600 VCS emulator for Uzebox built **100% on generic UzeNet Coprocessor primitives** (no Atari 2600 hardcoding in coprocessor firmware).

## Architecture & Features
- **100% Generic Coprocessor Offload (Zero Machine-Specific Firmware Code)**:
  - **MOS 6507 @ 1.193 MHz**: generic `COPROC_CPU_6502` (`19,912` cycles/frame, pipelined `NO_ACK`) + generic `COPROC_CPU_CTL_SET_ADDR_MAP` (13-bit bus mirroring for TIA, RIOT RAM/stack, RIOT I/O, and ROM)
  - **Declarative Bankswitching**: generic `COPROC_CMD_CPU_MEM_MAP` + `COPROC_CMD_CPU_BANK_MAP` supporting **2K**, **4K**, **8K F8**, **16K F6** in RAM (30 KiB arena), and **32K F4** via SPI Flash (`COPROC_MAP_FLASH_RO`)
  - **Beam Timing & RIOT 6532**: generic `COPROC_CMD_CPU_BEAM` (76 cyc/line, `WSYNC` `HALT_EOL`, swallowed TIA write tape `COPROC_BEAM_EXT_TAPE_SWALLOW`, collision read-barrier + in-place `COPROC_BEAM_EXT_VM_FLUSH`, lazy RIOT prescaled timer `INTIM`/`TIMINT`/`TIM1T..T1024T`)
  - **Client-Side TIA + Audio VM (`a2600_io_vm.c` via `vmcc`)**: parses the beam event tape on the coprocessor, drives generic GPU `COPROC_FB_OP_RASTER_LAYERS` (40-bit playfield + reflected/wrapped/multi-copy sprites + exact 15-bit pairwise hardware collisions `CXM0P`..`CXPPMM`), and drives 2 generic APU voices (`PULSE` + `LFSR`) streamed at 15,734 Hz via FAST16 4-bit ADPCM into UNOS double-buffered HSync PCM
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
