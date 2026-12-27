# UAquarius — Mattel Aquarius (1983) + Mini-Expander Emulator for Uzebox + UzeNet Coprocessor

Full-speed **Mattel Aquarius (1983)** emulator with full **Mini-Expander** support running 100% on generic UzeNet Coprocessor primitives (`COPROC_CPU_Z80`, `COPROC_IO_HOOK_FLAG_Z80_IO`, `FB_OP_SPRITE`, and 4-voice generic APU) with zero firmware hardcoding and zero flash wear.

## Authentic Hardware Emulated
- **CPU:** Zilog Z80A @ **3.579545 MHz** (`59,659` T-states/frame @ 60 Hz NTSC)
- **Video:** `40 × 24` character & `2 × 3` block-mosaic graphics (`$3028–$33E7` chars + `$3428–$37E7` independent per-cell foreground/background attributes) in the authentic **16-color TEA1002 palette** rendered 1:1 to `160 × 192`
- **Mini-Expander (`$F6/$F7`):** General Instrument **AY-3-8910 PSG** @ 1.789772 MHz (3 tone channels + LFSR noise + hardware envelope) streamed at 15,734 Hz `FAST16` ADPCM4, plus **Dual Hand Controllers** on AY Port A/B and **16 KiB Mini-Expander RAM** (`$4000–$7FFF`)
- **I/O:** 1-bit internal speaker (`$FC`), VSync status (`$FD`), and 8×6 Aquarius keyboard matrix (`$FF` with column mask on `A8..A15`)
- **System OS:** Auto-loads real 8 KiB `AQ2.ROM` / `AQUARIUS.ROM` from SD card, else boots our Clean-Room Open Aquarius S2 BASIC

## Built-In Games & Modes (Zero SD Card Required!)
- **`*ASTROSMASH '83`** — Mattel Aquarius flagship arcade shooter with falling meteors, spinners, UFOs, mountain skyline & AY-3-8910 audio
- **`*NIGHT STALKER`** — Classic 1983 bunker maze shooter against patrolling grey & red robots with suspenseful AY heartbeat bass
- **`*AQUA SNAFU '83`** — 4-trail 16-color Tron light-cycle arena (1P vs 3 smart AI or 2P / UzeNet Lockstep Netplay)
- **`<AQUARIUS BASIC>`** — Iconic 1983 cyan-and-black Aquarius S2 BASIC screen with 16-color TEA1002 palette bar, PS/2 typing & AY chime
- **SD / UzeNet:** Loads `.BIN` and `.ROM` cartridges from SD card, plus `[PUBLIC]` downloads and `[NET2P]` 2-player lockstep netplay on UzeNet platform `"aquarius"`

## Controls
- **D-Pad:** Mini-Expander Hand Controller (Move / Steer)
- **A / B:** Fire / AY Chime
- **PS/2 Keyboard:** Interactive Aquarius S2 BASIC typing
- **SELECT:** Open / Return to UAquarius Browser Menu
