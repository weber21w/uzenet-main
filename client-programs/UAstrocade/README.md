# UAstrocade — Bally Astrocade (1978) Emulator for Uzebox + UzeNet Coprocessor

**Experimental** **Bally Astrocade (1978)** emulator running on generic UzeNet Coprocessor primitives (`COPROC_CPU_Z80`, `COPROC_IO_HOOK_FLAG_Z80_IO`, `FB_OP_SPRITE`, and 4-voice generic APU) with zero Astrocade firmware hardcoding. Today it runs the bundled clean-room BIOS and programs; real BIOS images and commercial cartridges draw with the magic register, which is not emulated (see Limitations).

## Hardware Emulated
- **CPU:** Zilog Z80 @ **1.789772 MHz** (29,829 T-states/frame @ 60 Hz NTSC)
- **Video:** `160 × 102` 2bpp packed VRAM (`$4000–$4FFF`, rows 0–99 shown) scanline-doubled to `160 × 200` with a **256-color Bally Astrocade NTSC palette** (31 hues × 8 luminances + 8 grayscale), colour registers `$00–$03` (COL0R–COL3R) / `$04–$07` (COL0L–COL3L), `$0B` Color Block Transfer (`OTIR`/`OTDR` or `OUT ($0B),A`), and the **`$09` Horizontal Color Boundary** (bits 0–5 byte column, bits 6–7 background colour) giving **8 simultaneous colors** (4 Left + 4 Right)
- **Interrupts:** screen interrupt at the `$0F` INLIN line, enabled by `$0E` INMOD bit 3 (bit 2 = mode), vector byte in `$0D` INFBK
- **Sound:** Custom Bally Astrocade Sound Chip (`$10–$18`) — Master Oscillator + 3 Tone Generators + Vibrato LFO + Noise mapped to 4 generic APU voices streamed at 15,734 Hz `FAST16` ADPCM4
- **Memory:** 8 KiB System BIOS (`$0000–$1FFF`, loads `ASTRO.ROM`/`BALLY.ROM` from SD if present, else the Clean-Room Open Astrocade BIOS), 8 KiB Cartridge ROM (`$2000–$3FFF`), 4 KiB Screen RAM (`$4000–$4FFF`), and 12 KiB Blue RAM / Expansion RAM (`$5000–$7FFF`). Needs a coprocessor arena of at least 48 KiB (so not an ESP8266).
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

## Limitations
- **Magic register / expand (`$0C`, `$19`) and intercept (`$08` read) are not emulated.** On the Astrocade, writes to `$0000–$3FFF` go through the magic unit (shift, rotate, flop, expand, OR/XOR) into screen RAM; here that range is read-only ROM and the IO hook only sees Z80 ports, so those writes are lost. The real BIOS and most commercial carts draw this way and therefore show nothing useful. This needs a coprocessor firmware feature (memory writes to an address range routed to the IO VM while reads stay on the ROM map).
- **Screen interrupt:** the coprocessor Z80 does not tell the IO VM when it takes an interrupt, so INMOD mode 0 ("hold until acknowledged") is approximated by holding the line for one scanline, and IM 2 uses vector byte `$00` instead of INFBK.
- Hi-res mode (`$08` bit 0) is ignored, the palette is applied per frame (no mid-frame colour changes), and rows 100–101 are not shown.
