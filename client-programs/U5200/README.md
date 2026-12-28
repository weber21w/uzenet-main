# U5200 — Atari 5200 SuperSystem (1982) Emulator for Uzebox + UzeNet Coprocessor

Full-speed **Atari 5200 SuperSystem (1982)** emulator built 100% on generic UzeNet Coprocessor primitives (zero firmware or WASM changes!):

- **CPU:** MOS 6502C ("SALLY") @ 1.7897725 MHz (`29,868` cycles/frame NTSC) via `COPROC_CPU_6502` + `CPU_MEM_MAP`
- **Memory Map:** 16 KiB System RAM (`$0000–$3FFF`), 32 KiB Cartridge Space (`$4000–$BFFF`), 4 KiB Open Atari 5200 BIOS (`$F000–$FFFF`, or drop real `5200.ROM` on SD card)
- **Custom Chips (`a5200_io_vm.c` trapping `$C000–$EFFF`):**
  - **GTIA (`$C000–$CFFF`):** 128→16 Atari NTSC palette, 4 Hardware Players (`P0..3`), 4 Hardware Missiles (`M0..3`), Hardware Collision Latches (`M0PF..P3PL`, `HITCLR`), Bottom Fire (`TRIG0–3`), Controller Mux (`CONSOL`)
  - **ANTIC (`$D400–$D7FF`):** Display List DMA (Modes `2`, `6`, `7`, `D`, `E`, `F`, Blank, LMS, JMP, JVB) + **Real Display List Interrupts (DLI NMI)** & VBI NMI!
  - **POKEY (`$E800–$EFFF`):** 4-channel audio (`PULSE` + `LFSR` @ `15,734 Hz` ADPCM4), Analog Joystick Pots (`POT0–POT7`, `$10..$D4` center `$72`), Top Fire (`SKSTAT` bit 3), 5200 Keypad (`KBCODE` + KBD IRQ), 17-bit LFSR `RANDOM`
- **Zero-Flash-Wear Arena RO:** BIOS and all 3 built-in games (plus 4K/8K SD carts) run 100% in Arena RAM; 16K/32K external `.A52`/`.BIN` SD carts use automatic Flash Slot mapping.

## Built-In Software (Zero SD Card Required!)
1. **`*SUPER BREAKOUT` (`SBREAK.A52`)** — The 1982 Atari 5200 pack-in classic with a 6-row DLI rainbow brick wall, smooth `POT0` analog paddle, and POKEY shatter chimes.
2. **`*MISSILE CMD 5200` (`MISSILE.A52`)** — 2D analog `POT0`/`POT1` crosshair aiming, 6 glowing cyan cities, 4 incoming red ICBMs, chain-reaction fireballs, and POKEY LFSR explosions.
3. **`*SPACE DUNGEON` (`DUNGEON.A52`)** — Atari 5200 exclusive neon cyber-maze with patrolling Killer Robots, Death Square, Gold Treasure Chalices, directional laser fire, and GTIA hardware collisions.
4. **`<ATARI 5200 BIOS>`** — Iconic 1982 Atari 5200 SuperSystem rainbow splash + live `POT0`/`POT1` analog stick crosshair and POKEY 4-channel sound console.

## Controls
- **D-Pad / Arrow Keys:** Analog Joystick (`POT0` / `POT1`)
- **A / B (`S` / `A`):** Bottom Fire Button (`TRIG0`) / Launch / POKEY Chime
- **X / Y:** Top Fire Button (`SKSTAT` bit 3)
- **Start (`Enter`):** Atari 5200 Keypad `START`
- **L / R:** Atari 5200 `PAUSE` / `RESET` (in-game) or Switch Browser Tabs (in menu)
- **Select (`Tab`):** Open / Close U5200 Game Browser (`[GAMES]` / `[PUBLIC]` / `[NET2P]` on platform `a5200`)
