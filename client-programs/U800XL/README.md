# U800XL — Atari 800XL / 130XE (64K) / XEGS / Atari 5200 Emulator for Uzebox + UzeNet Coprocessor

A unified Atari 8-bit computer & console emulator running **100% on generic UzeNet Coprocessor primitives with zero Atari-specific firmware hardcoding**:

- **Systems Supported (auto-detected by extension & `.CAR` header)**:
  - **Atari 800XL / 130XE (64K)**: 6502C @ 1.7897725 MHz, up to 64 KiB address space (`16 KiB` base RAM + `32 KiB` high RAM `$4000–$BFFF` via `SLOT_RAM_HI` on 64K hosts; graceful `16 KiB` fallback on 30 KiB ESP8266), PIA `PORTB` (`$D301`) BASIC ROM MMU, ANTIC Display List & PMG DMA seamlessly from `$0000–$FFFF` (using `SYS_DISPATCH` for high RAM), `.A8`/`.CAR`/`.XEX`.
  - **Atari XEGS & Bank-Switched Cartridges (up to 128 KiB)**: Native `$D500–$D5FF` hardware bank-switching via `COPROC_CMD_CPU_BANK_MAP` supporting **XEGS** (32K/64K/128K `.CAR` types 12–14/23–25/33–35 & raw 32K–128K `.A8`/`.XEG`), **MegaCart** (16K–128K), **AtariMax 128K**, and **Williams 32K/64K**.
  - **Atari 5200** (`.A52` & `.CAR` types 4/6/16/19/20): Authentic 5200 memory map (`$C000` GTIA, `$D400` ANTIC, `$E800` POKEY + `POT0..POT3` analog sticks + Top/Bottom fire + 5200 keypad), 8K/16K (1-chip & 2-chip)/32K carts, and built-in **Clean-Room 2 KiB Atari 5200 BIOS** (`$F800–$FFFF`, with automatic real `5200.ROM` override from SD or EmuNet).
- **Custom Chips (`a800_io_vm.c`, `vmcc` `IO_HOOK_VM`)**:
  - **ANTIC**: Display List DMA (Modes 2, 4, 5, 6, 7, D, E, F + Blank/LMS/JMP/JVB + VBI NMI).
  - **GTIA**: 128-color NTSC hue/luma mapper, 4 Hardware Players (`P0..P3`) + 4 Hardware Missiles (`M0..M3`), hardware collision latches (`M0PL..P3PL`).
  - **POKEY**: 4-channel audio (PULSE + LFSR noise -> 15,734 Hz FAST16 ADPCM4), hardware `RANDOM`, keyboard/keypad IRQ, and 5200 `POT0..POT7`.
- **Optional System ROMs (SD or EmuNet `a800`)**: `ATARIXL.ROM` (16K), `ATARIBAS.ROM` (8K), `5200.ROM` (2K).
- **Bundled Clean-Room Software**:
  - Built-in `<ATARI BASIC>` Open OS & Mini-BASIC
  - `STARRAID.A8` (8K 800XL Space Action)
  - `TANKXL.A8` (8K 800XL 2P Tank Arena / Netplay Duel)
  - `XEGSWARS.CAR` (32K XEGS `.CAR` Type 13 multi-sector bank-switched shooter)
  - `A5200INV.A52` (16K Atari 5200 Galactic Invaders with analog `POT0` steering)
  - `XE130DEM.XEX` (Atari 130XE 64K High-RAM DMA & POKEY synth showcase)

## Controls
- **800XL / 130XE / XEGS**: D-Pad = Joystick, `A`/`B`/`Y` = Fire, `START`/`L`/`R` = Console START/SELECT/OPTION, `SELECT` = Menu.
- **Atari 5200**: D-Pad = Analog `POT0`/`POT1`, `B`/`A` = Bottom Fire (`TRIG0`), `Y`/`X` = Top Fire (`SKSTAT`), `START`/`L`/`R` = 5200 Keypad START/PAUSE/RESET, PS/2 `0–9`/`*`/`#` = full 5200 keypad, `SELECT` = Menu.

## Build
```sh
make -C default
```
