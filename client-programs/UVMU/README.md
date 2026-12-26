# UVMU — Sega Dreamcast VMU (1998) Emulator for Uzebox + UzeNet Coprocessor

100% client-side Sanyo LC8670 ("Potato") 8-bit handheld emulator running on generic UzeNet Coprocessor primitives:
- **CPU**: Sanyo LC8670 8-bit microcontroller (full instruction set + 512 B banked WRAM + SFRs + XRAM)
- **Display**: Authentic **48×32** monochrome LCD rendered crisp 3× (**144×96**) inside an iconic Dreamcast VMU shell with live status icons (`FILE`/`GAME`/`CLK`/`MEM`) and live button indicators
- **Audio**: Timer 1 PWM piezo buzzer (`$118`/`$11A`/`$11B`) -> 15.7 kHz ADPCM4 APU
- **Bundled Native LC8670 `.VMS` Games**:
  - `CHAOADV.VMS` — Chao Runner Adventure (jump obstacles, grab fruit, VMU piezo melodies)
  - `VMUBRK.VMS` — 48×32 Dreamcast Brick Breaker
  - `VMUPONG.VMS` — 1P/2P `[NET2P]` VMU-to-VMU Link Pong
- **Compatibility**: Runs standard `.VMS` and `.BIN` Dreamcast VMU binaries up to 16 KiB via SD or EmuNet (`vmu` hub)!
