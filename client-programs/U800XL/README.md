# U800XL — Atari 800XL Emulator for Uzebox + UzeNet Coprocessor

A full Atari 800XL (1983) emulator running **100% on generic UzeNet Coprocessor primitives with zero Atari-800-specific firmware hardcoding**:

- **CPU**: MOS 6502C "SALLY" @ `1.7897725 MHz` (`29,868` cycles/frame) via generic `COPROC_CPU_6502` + `COPROC_CMD_CPU_MEM_MAP` (16 KiB RAM + Atari OS + 8K/16K `.A8`/`.CAR` cartridges & `.XEX` executables).
- **Custom Chips (`a800_io_vm.c`, `vmcc` `IO_HOOK_VM` on `$D000–$D7FF`)**:
  - **ANTIC (`$D400–$D40F`)**: Real Display List DMA (`Blank`, `JMP`/`JVB`, `LMS`, `Mode 2` 40×24 text, `Mode 6/7` 5-color big text, `Mode D` 160×96 4-color, `Mode E` 160×192 4-color, `Mode F`), `VCOUNT`, `PMBASE`, `VBI NMI`, and idle-poll fast-forward.
  - **GTIA (`$D000–$D01F`)**: 128-color NTSC hue/luma mapper, 4 Hardware Players (`P0..P3`) + 4 Hardware Missiles (`M0..M3`) with 1x/2x/4x sizing, hardware collision latches (`M0PL..P3PL`), `TRIG0..3`, and `CONSOL` keys.
  - **POKEY (`$D200–$D20F`)**: 4 simultaneous audio channels (Pure Tone PULSE + Poly4/5/17 LFSR noise) -> 15,734 Hz FAST16 ADPCM4 -> HSync double-buffered PCM mixer, plus hardware 17-bit LFSR `RANDOM` and keyboard IRQ (`KBCODE`).
  - **PIA (`$D300–$D303`)**: P1 & P2 Atari joystick ports.
- **Bundled Clean-Room Software**:
  - Built-in **Clean-Room Open Atari 800XL OS + Blue-Screen Mini-BASIC** (`<ATARI BASIC>` in `[SD]` tab; auto-detects real `ATARIXL.ROM` 16K on SD if present).
  - `default/STARRAID.A8` (8 KiB) — 1P split-screen ANTIC Mode 6 + Mode D space action with 4 GTIA PMG ships/lasers and 4-ch POKEY music/SFX.
  - `default/TANKXL.A8` (8 KiB) — 2P split-screen Tank Arena duel with GTIA PMG tanks/shells, hardware collisions, and 4-ch POKEY SFX (auto-AI until P2 moves or in 2P UzeNet netplay).
- **Networking (`[SD]` / `[PUBLIC]` / `[NET2P]`)**:
  - Connects to `uzenet-emunet` on platform `"a800"` for Public `.A8`/`.CAR`/`.XEX` catalog downloads, 2P lockstep netplay, and automatic Host→Client CRC32-verified ROM transfer.
