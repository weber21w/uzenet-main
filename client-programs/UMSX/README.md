# UMSX — MSX1 (1983) Emulator for Uzebox + UzeNet Coprocessor

UMSX emulates a 64K **MSX1** home computer on an ATmega644 Uzebox paired with the UzeNet Coprocessor — with **zero MSX-specific firmware hardcoding**.

## Architecture
- **CPU**: Generic `COPROC_CPU_Z80` @ 3.579545 MHz NTSC (`59,659` T-states/frame @ 60 Hz).
- **Hardware VM** (`msx_io_vm.c`, compiled via `vmcc`):
  - **TMS9918A VDP** (`$98`/`$99`, 16 KiB VRAM): SCREEN 0 (40×24 text), SCREEN 1 (32×24), SCREEN 2 (256×192 per-scanline 2-color attributes), SCREEN 3 (multicolor), plus 32 hardware sprites (8×8 & 16×16, 1×/2× mag, early clock, 5th-sprite & VBlank `/INT`), scaled via crisp 8:5 Bresenham to `160×192` 4bpp with authentic TMS9918A 16-color palette.
  - **AY-3-8910 PSG** (`$A0`/`$A1`/`$A2` @ 1.7897725 MHz): 3 tone channels + noise LFSR + 16-shape hardware envelope on 4 generic APU voices, plus Reg 14/15 dual MSX joystick ports.
  - **8255 PPI** (`$A8`–`$AB`): Primary slot register + 11×8 MSX keyboard matrix.
- **BIOS & Cartridges**:
  - Auto-loads a real 32 KiB `MSX.ROM` or `MSX1.ROM` from SD if present; otherwise boots the built-in **Clean-Room Open MSX1 BIOS & MSX-BASIC 1.0** (with standard MSX1 BIOS jump vectors `$0041–$0156` and `$1BBF` font).
  - Loads standard 8 KiB / 16 KiB / 32 KiB MSX1 `"AB"` `.ROM` / `.MX1` cartridges (auto-detects `$4000` vs `$8000` load address from the `"AB"` header's `INIT` vector!).
  - Bundled SCREEN 2 games: **`KNIGHT.ROM`** (1P castle action platformer) and **`MSX2P.ROM`** (2P Star Arena duel).
- **Networking**: 3-tab `[SD]` / `[PUBLIC]` / `[NET2P]` browser on `uzenet-emunet` platform `"msx"` with Host→Client ROM transfer and 2P lockstep netplay.
