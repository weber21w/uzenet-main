# UAquarius — Mattel Aquarius (1983) + Mini-Expander Emulator for Uzebox + UzeNet Coprocessor

A **Mattel Aquarius (1983)** emulator with Mini-Expander sound and hand controllers, running on generic UzeNet Coprocessor primitives (`COPROC_CPU_Z80`, `COPROC_IO_HOOK_FLAG_Z80_IO`, `FB_OP_SPRITE`, and a 4-voice generic APU) with no firmware changes and no flash wear. It needs a coprocessor arena of at least 48 KiB (so not an ESP8266); 16 KiB cartridges also need about 53 KiB.

## What is emulated
- **CPU:** Zilog Z80A @ **3.579545 MHz** (`59,659` T-states/frame @ 60 Hz NTSC)
- **Video:** `40 × 24` character & `2 × 3` block-mosaic graphics (`$3028–$33E7` chars + `$3428–$37E7` per-cell foreground/background attributes) in the 16-color TEA1002 palette, drawn at `160 × 192`: each 8-pixel character is squeezed to 4 pixels (a 2:1 horizontal downscale). The border colour is not shown.
- **Cartridges:** 4 KiB (at `$E000`, mirrored at `$F000`), 8 KiB (`$E000–$FFFF`) and 16 KiB (`$C000–$FFFF`) images, and the `$FF` scrambler (cartridge reads XORed with the value written to `$FF`).
- **Mini-Expander (`$F6/$F7`):** General Instrument **AY-3-8910 PSG** @ 1.789772 MHz (3 tone channels + LFSR noise + envelope) streamed at 15,734 Hz `FAST16` ADPCM4, plus two hand controllers on AY Port A/B (a simple bitmask, not the real 16-direction disc codes).
- **RAM:** 16 KiB RAM cartridge at `$4000–$7FFF` (always present).
- **I/O:** 1-bit internal speaker (`$FC`, sharing a voice with AY channel A), VSync status (`$FD`, bit 0 = 0 during the vertical blank), and the 8×6 keyboard matrix (`$FF` with column mask on `A8..A15`). Not emulated: printer (`$FE`), cassette input, the `$FD` write (CP/M remap).
- **System OS:** Loads a real 8 KiB `AQ2.ROM` / `AQUARIUS.ROM` from the SD card if present, else boots the clean-room Open Aquarius S2 BASIC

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
