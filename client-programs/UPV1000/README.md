# UPV1000 — Casio PV-1000 (1983) Emulator for Uzebox + UzeNet Coprocessor

100% client-side Casio PV-1000 home console emulator running on generic UzeNet Coprocessor primitives (zero firmware hardcoding):

- **CPU**: Native Zilog Z80 @ 3.579545 MHz (`COPROC_CPU_Z80`, 59,736 T-states/frame @ 60 Hz)
- **VDP**: NEC `D65010G031` — 32×24 tilemap (`$B800–$BAFF`, 30 visible cols `2..31`), 256 B work RAM (`$BB00–$BBFF`), 1 KiB PCG RAM (`$BC00–$BFFF`), 32 B/tile RGB111 bitplanes, 8 authentic colors, ports `$FE/$FF`
- **Audio**: 3-channel square-wave PSG (`$F8–$FA`) + XOR modulation (`$FB`) mapped to hardware APU voices
- **Controls**: Full 4×4 dual-controller matrix (`$FC/$FD`) + 2-player EmuNet lockstep (`pv1000` hub)
- **Bundled Native PV-1000 Z80 `.BIN` Games**:
  - `PVSTAR.BIN` — Vertical Space Shooter (8 KiB real PV-1000 ROM)
  - `PVDIG.BIN` — Underground Gem Digger & Monster Chase (8 KiB real PV-1000 ROM)
  - `PVDUEL.BIN` — 1P/2P `[NET2P]` Cyber Arena Tank Duel (8 KiB real PV-1000 ROM)
- **Compatibility**: Drop any standard 8 KiB, 16 KiB, or 32 KiB Casio PV-1000 `.BIN` cartridge onto SD or the EmuNet `pv1000` catalog!
