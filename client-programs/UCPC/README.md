# UCPC — Amstrad CPC 464 Emulator for Uzebox + UzeNet Coprocessor

Full-speed **Amstrad CPC 464** emulator running 100% on generic UzeNet Coprocessor primitives (**zero CPC-specific firmware hardcoding!**):

- **CPU**: `COPROC_CPU_Z80` @ `4.00 MHz` (`80,000` T-states / 50 Hz PAL frame, 300 Hz Gate Array `IM 1` interrupts).
- **Video**: Native **pixel-perfect `160×200×16-color` Mode 0** (exact 1:1 with Uzebox `160×200` 4bpp!), plus **Mode 1 (`320×200` 4-color Locomotive BASIC)** and **Mode 2 (`640×200` 2-color)**, with **live dynamic 27-color Amstrad Gate Array palette updates** and **HD6845 CRTC R12/R13 hardware scrolling** in `cpc_io_vm.c`.
- **Audio**: Authentic **AY-3-8912 3-channel + noise PSG** @ `1.00 MHz` driven via the 8255 PPI (`$F4xx`–`$F6xx`) mapped onto 4 generic coprocessor APU voices.
- **Memory**: Full **64K CPC** (`16K` OS/Cart ROM + `32K` `$4000–$BFFF` RAM + `16K` `$C000–$FFFF` VRAM) in CUzeBox/Web (`60 KiB` arena), with graceful compact fallback (`30 KiB` arena) on real ESP8266.
- **Software & Formats**:
  - Built-in **Clean-Room Open CPC 464 OS & Locomotive Mini-BASIC** (or drop a real 16 KiB `OS464.ROM` on SD to auto-boot it!).
  - Strict `.CPX` / `.SNA` (Amstrad `"MV - SNA"` snapshots) / `.CPR` SD browser.
  - Bundled 16-color Mode-0 homebrew games: **`ROLAND.CPX`** (1P action platformer) and **`CPC2P.CPX`** (2P Laser Tanks Arena).
- **Networking**: 3-tab Browser (`[SD]` / `[PUBLIC]` / `[NET2P]`) on `uzenet-emunet` platform `"cpc"` with CRC32-verified Host→Client ROM transfer and 2P lockstep netplay!
