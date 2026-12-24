# USPEC — Sinclair ZX Spectrum 16K/48K Emulator for Uzebox + UzeNet Coprocessor

Runs 100% on generic UzeNet Coprocessor primitives (**zero Spectrum-specific firmware code**):
- **Zilog Z80A @ 3.50 MHz** (`69,888` T-states/frame, `IM 1` 50 Hz VBlank `/INT` pulse + `HALT` fast-forward) via `COPROC_CPU_Z80` + `CPU_MEM_MAP`.
- **Client-side `spec_io_vm.c` (`vmcc` 16-bit `COPROC_IO_HOOK_FLAG_Z80_IO`)**:
  - **ULA Video**: `256×192` interleaved bitmap (`$4000–$57FF`) + `32×24` color attributes (`$5800–$5AFF`, `INK`, `PAPER`, `BRIGHT`, `FLASH`) rendered to `160×192` 4bpp (`32 × 5 = 160` px exact!) with the authentic 15-color ZX Spectrum palette.
  - **ULA Beeper + AY-3-8912 PSG**: 1-bit EAR speaker (`OUT ($FE)` bit 4) via cycle-accurate `COPROC_APU_W_PIN_EDGE` @ `3.50 MHz` + 3-channel AY-3-8912 (`$FFFD`/`$BFFD`) via 4 generic APU voices (`PULSE` + `LFSR`).
  - **Inputs**: Full 8×5 keyboard matrix (`$FEFE–$7FFE`), Kempston joystick (`$1F`), and Sinclair Interface 2 P1/P2 joysticks (`$EFFE`/`$F7FE`).
- **48K / 24K Auto-Detection**: Allocates full 48 KiB RAM (`$4000–$FFFF`) in Web/CUzeBox (`56 KiB` arena) and gracefully falls back to 24 KiB RAM (`$4000–$9FFF`) on real ESP8266 (`30 KiB` arena).
- **ROMs & Formats**: Auto-detects real 16 KiB `48.ROM` on SD card (else Clean-Room Open Spectrum OS + `$3D00` font), and loads `.SPX` (16 KiB Interface 2 cart), `.SNA` (48K snapshot), and `.TAP` (Sinclair tape CODE).
- **Bundled Clean-Room Games**: `JETMAN.SPX` (1P Jetpac-style arcade) & `SPEC2P.SPX` (2P Neon Light-Cycles Arena for 2P UzeNet lockstep netplay).
