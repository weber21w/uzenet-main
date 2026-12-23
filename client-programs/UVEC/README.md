# UVEC — GCE Vectrex (1982) Emulator for Uzebox + UzeNet Coprocessor

A **100% generic-coprocessor** GCE Vectrex vector-CRT emulator for Uzebox (zero Vectrex-specific code in coprocessor firmware!):

- **CPU**: Generic Motorola 6809 core (`COPROC_CPU_6809`, 1.500 MHz) with `CPU_MEM_MAP` and `ADDR_MAP`.
- **VIA + Vector Integrator + AY-3-8912**: Client-side `vmcc` VM (`vec_io_vm.c`) trapping 6522 VIA (`$D000–$D00F`), driving analytical vector beam integration, 4bpp phosphor persistence decay (`COPROC_FB_OP_PAL_REMAP`), batched clipped vector lines (`COPROC_FB_OP_LINE_BATCH`), and 4 generic APU voices (3 `PULSE` + 1 `LFSR`).
- **BIOS**: Automatically loads a real 8 KiB `BIOS.BIN` / `EXEC.BIN` from SD when present, or falls back seamlessly to the built-in 4 KiB Clean-Room Open Vectrex Mini-BIOS (`vec_bios_gen.h`) so standard Exec cartridges run immediately out-of-the-box.
- **Display & Controls**:
  - `L` cycles 4 CRT themes: **Color Overlay**, **P4 White**, **P31 Green**, **P3 Amber**.
  - `R` cycles phosphor persistence: **Medium Trail**, **Crisp**, **Long Trail**.
  - `D-Pad`: Analog joystick; `Y / B / X / A`: Vectrex Buttons 1 / 2 / 3 / 4; `SELECT`: Cartridge Browser (`[SD]` / `[PUBLIC]` / `[NET2P]`).
- **Included Clean-Room Homebrews**:
  - `ASTEROID.VEC` (1P rotating vector asteroids shooter)
  - `VECDUEL.VEC` (2P simultaneous vector space duel — local 2P & UzeNet 2P netplay!)
