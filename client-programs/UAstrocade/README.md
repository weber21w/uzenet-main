# UAstrocade — Bally Astrocade (1978) Emulator for Uzebox + UzeNet Coprocessor

Full-speed **Bally Astrocade (1978)** emulator running 100% on generic UzeNet Coprocessor primitives (`COPROC_CPU_Z80`, `COPROC_IO_HOOK_FLAG_Z80_IO`, `FB_OP_SPRITE`, and 4-voice generic APU) with zero Astrocade firmware hardcoding.

## Authentic Hardware Emulated
- **CPU:** Zilog Z80 @ **1.789772 MHz** (29,829 T-states/frame @ 60 Hz NTSC)
- **Video:** `160 × 100` 2bpp packed VRAM (`$4000–$4FFF`) scanline-doubled 1:1 to `160 × 200` with the authentic **256-color Bally Astrocade NTSC palette** (31 hues × 8 luminances + 8 grayscale), `$0B` Color Block Transfer (`OTDR`), and **`$09` Horizontal Color Boundary** giving **8 simultaneous colors per scanline** (4 Left + 4 Right)
- **Sound:** Custom Bally Astrocade Sound Chip (`$10–$18`) — Master Oscillator + 3 Tone Generators + Vibrato LFO + Noise mapped to 4 generic APU voices streamed at 15,734 Hz `FAST16` ADPCM4
- **Memory:** 8 KiB System BIOS (`$0000–$1FFF`, loads real `ASTRO.ROM`/`BALLY.ROM` from SD if present, else Clean-Room Open Astrocade BIOS), 8 KiB Cartridge ROM (`$2000–$3FFF`), 4 KiB Screen RAM (`$4000–$4FFF`), and 12 KiB Blue RAM / Expansion RAM (`$5000–$7FFF`)
- **Controls:** 4 Hand Controllers (`$10–$13`), 24-Key Keypad (`$14–$17`, SNES shortcuts + PS/2 keyboard), and 4 Analog Twist Knobs (`$1C–$1F`, smooth SNES `L`/`R` shoulder rotation)

## Built-In Games & Modes (Zero SD Card Required!)
- **`*GUN FIGHT '78`** — Classic 1978 Wild West 1P-vs-AI / 2P duel with 8-color split, moving stagecoach, cacti, wall ricochets, and L/R gun elevation aiming
- **`*SPACE FORTRESS`** — 360° arcade space shooter against a pulsing shielded fortress and homing mines
- **`*CHECKMATE '78`** — 4-cycle Tron light-cycle arena (P1 + P2/AI + 2 smart CPU rivals) with 8-color neon split
- **`<ASTROCADE BIOS>`** — Built-in 1978 Scribbling & live 256-color NTSC hue wheel studio (or boots real `ASTRO.ROM`/`BALLY.ROM` from SD)
- **SD / UzeNet:** Supports `.BIN` and `.ROM` cartridges from SD card, plus `[PUBLIC]` downloads and `[NET2P]` 2-player lockstep netplay on UzeNet platform `"astrocade"`

## Controls
- **D-Pad:** Hand Controller Joystick
- **A / B:** Hand Controller Trigger
- **L / R:** Analog Twist Knob (aim / hue wheel)
- **START / X / Y:** Keypad `1/GO`, `2`, `3`
- **SELECT:** Open / Return to UAstrocade Browser Menu
