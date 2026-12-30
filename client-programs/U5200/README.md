# U5200 — Atari 5200 SuperSystem (1982) Emulator for Uzebox + UzeNet Coprocessor

**Atari 5200 SuperSystem (1982)** emulator built on generic UzeNet Coprocessor primitives (no firmware or WASM changes). It runs its built-in programs; commercial carts may run where they stay inside what is emulated below.

- **CPU:** MOS 6502C ("SALLY") @ 1.7897725 MHz (`29,868` cycles/frame NTSC) via `COPROC_CPU_6502` + `CPU_MEM_MAP`
- **Memory Map:** 16 KiB System RAM (`$0000–$3FFF`), 32 KiB Cartridge Space (`$4000–$BFFF`; 16K carts are mapped one-chip or two-chip by a guess from their JSR/JMP targets), 4 KiB clean-room BIOS (`$F000–$FFFF`, character set at `$F800`), or drop a real 2 KiB `5200.ROM` on the SD card
- **Custom Chips (`a5200_io_vm.c` trapping `$C000–$EFFF`):**
  - **GTIA (`$C000–$CFFF`):** 128→16 colour palette, 4 players (`P0..3`) and 4 missiles (`M0..3`) with whole-frame registers (no per-DLI P/M changes, no `PRIOR`/`VDELAY`), player/missile-vs-player collisions only (one bounding box per object per frame; `M0PF`/`P0PF` playfield collisions are never set), `HITCLR`, Bottom Fire (`TRIG0–3`), Controller Mux (`CONSOL`)
  - **ANTIC (`$D400–$D7FF`):** display list modes `2`–`F` plus Blank, LMS, JMP, JVB, read through the 5200 memory map (display lists, screen data and character sets may sit in RAM, cart ROM or BIOS ROM), narrow/normal/wide playfields, `CHBASE` character sets, `CHACTL` inverse/blank, DLI and VBI NMIs at their scanlines, `VCOUNT`. Not emulated: `HSCROL`/`VSCROL`, `WSYNC` (the coprocessor's 6502 core can't stall the CPU), mode 3 descenders, the 4K wrap of the screen-memory counter
  - **POKEY (`$E800–$EFFF`):** 4-channel audio (`PULSE` + 4/5/9/17-bit `LFSR` @ `15,734 Hz` ADPCM4) with `AUDCTL` clocks and 16-bit joins (no high-pass filters; volume-only "sample" mode is silent), Analog Joystick Pots (`POT0–POT7`, `$10..$D4` center `$72`), Top Fire (`SKSTAT` bit 3), 5200 Keypad (`KBCODE` + keypad IRQ), `RANDOM` (a pseudo-random stand-in, not POKEY's poly counter); no POKEY timer IRQs
- **Clean-room BIOS:** NMI dispatcher (DLI → `VDSLST`; VBI saves A/X/Y → `VVBLKI`), default VBI with the real BIOS's shadow copy (`SDLSTL/H`, `SDMCTL`, `PCOLR0–3`, `COLOR0–4`, `PADDL0–7`), `VVBLKD` exit at `XITVBL` (`$FCB2`), IRQ handler that acknowledges the keypad IRQ and calls `VKYBDI`. Carts that call other routines inside the real BIOS need the real `5200.ROM`.
- **Coprocessor:** needs a 56 KiB arena (so no ESP8266).
- **Arena RO:** the BIOS, the 3 built-in games and 4K/8K SD carts run from arena RAM; 16K/32K `.A52`/`.BIN` carts are written to a flash slot and mapped from there.

## Built-In Software (Zero SD Card Required!)
1. **`*SUPER BREAKOUT` (`SBREAK.A52`)** — The 1982 Atari 5200 pack-in classic with a 6-row DLI rainbow brick wall, smooth `POT0` analog paddle, and POKEY shatter chimes.
2. **`*MISSILE CMD 5200` (`MISSILE.A52`)** — 2D analog `POT0`/`POT1` crosshair aiming, 6 glowing cyan cities, 4 incoming red ICBMs, chain-reaction fireballs, and POKEY LFSR explosions.
3. **`*SPACE DUNGEON` (`DUNGEON.A52`)** — Atari 5200 exclusive neon cyber-maze with patrolling Killer Robots, Death Square, Gold Treasure Chalices, directional laser fire, and GTIA hardware collisions.
4. **`<ATARI 5200 BIOS>`** — Iconic 1982 Atari 5200 SuperSystem rainbow splash + live `POT0`/`POT1` analog stick crosshair and POKEY 4-channel sound console.

## Controls
- **D-Pad / Arrow Keys:** Analog Joystick (`POT0` / `POT1`)
- **A / B (`S` / `A`):** Bottom Fire Button (`TRIG0`) / Launch / POKEY Chime
- **X / Y:** Top Fire Button (`SKSTAT` bit 3)
- **Start (`Enter`):** Atari 5200 Keypad `START` (only `START`/`PAUSE`/`RESET` exist; the number keys aren't mapped)
- **L / R:** Atari 5200 `PAUSE` / `RESET` (in-game) or Switch Browser Tabs (in menu)
- **Select (`Tab`):** Open / Close U5200 Game Browser (`[GAMES]` / `[PUBLIC]` / `[NET2P]` on platform `a5200`)
