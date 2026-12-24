# USupervision — Watara Supervision (1992) Emulator for Uzebox + UzeNet Coprocessor

Full-speed **Watara Supervision** handheld emulator running on an ATmega644 Uzebox paired with the UzeNet Coprocessor — with **exact 1:1 `160×160` LCD pixel mapping** and **zero coprocessor firmware or WASM changes**.

## Architecture
- **CPU**: Generic `COPROC_CPU_6502` @ 4.0 MHz (`66,667` cycles/frame @ 60 Hz) with `COPROC_IO_HOOK_VM` trapping `$2000–$203F` + declarative hardware bank switching (`COPROC_CMD_CPU_BANK_MAP` on `$2026 >> 5` for 64K/128K ROMs).
- **1:1 `160×160` 4-Shade Dot-Matrix LCD** (`sv_io_vm.c`, `$4000–$5FFF` 8 KiB 2bpp VRAM, 48 B/line):
  - Pixel-perfect 1:1 mapping into `y = 16..175` of our `160×192` 4bpp display, framed by an authentic 1992 Watara Supervision LCD bezel and power LED.
  - Full hardware X/Y pixel scrolling (`$2002`/`$2003`) + per-strip rolling hash dirty tracking.
  - **4 Live LCD Palettes** (`SELECT` cycles instantaneously): Classic Olive STN, TV-Link Color, Pocket Silver, Backlit Amber.
- **Audio**: 2× variable-duty Pulse channels (`$2010–$2017`) + 7-bit/15-bit LFSR Noise channel (`$2028–$202A`) on 3 generic APU voices → 15,734 Hz `FAST16` ADPCM4.
- **Cartridges**: Up to **128 KiB** `.SV` cartridges (`<= 32 KiB` directly in arena with zero flash writes; `64 KiB / 128 KiB` via firmware-managed `COPROC_CMD_FLASH_SLOT` + `COPROC_CMD_CPU_BANK_MAP`).
- **Bundled `.SV` Games**:
  - `SVCRYST.SV` — **Crystball SV**: 4-shade brick breaker with shaded bricks, paddle physics, and 2-ch chiptune + shatter noise.
  - `SVFALCN.SV` — **Eagle Plan SV**: Hardware Y-scrolling (`$2003`) vertical shooter with fighter jet, twin lasers, swooping enemy squadrons, and explosions.
  - `SVDUEL.SV` — **Link Duel 2P**: 2-Player UzeNet Link-Cable (`$2021`) Star Arena (also playable solo vs AI).
- **Networking**: 3-tab `[SD]` / `[PUBLIC]` / `[NET2P]` browser on `uzenet-emunet` platform `"supervision"` with Host→Client `.SV` transfer and 2P lockstep Link Cable netplay.

## Controls
| Action | SNES Gamepad |
|---|---|
| D-Pad | Supervision D-Pad |
| `A` / `Y` | Supervision `A` |
| `B` | Supervision `B` |
| `START` | Supervision `START` |
| `SELECT` | Cycle 4 Live LCD Palettes (Olive / TV-Link / Silver / Amber) |
| `X` | Return to Browser Menu |
| `L` / `R` (Menu) | Switch `[SD]` / `[PUBLIC]` / `[NET2P]` Tabs |
