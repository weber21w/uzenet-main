# UINTV — Mattel Intellivision Emulator for Uzebox + UzeNet Coprocessor

A Mattel Intellivision (1979) emulator running on the Uzebox (ATmega644 + 128 KiB SPI RAM) by offloading the 16-bit CP1610 CPU, AY-3-8900 STIC graphics, and AY-3-8914 PSG sound onto the UzeNet ESP8266 / WebAssembly coprocessor.

## Architecture
- **CPU**: Native General Instrument **CP1610** 16-bit word-addressed core (`COPROC_CPU_CP1610`, 894.886 kHz, 14,915 cycles/frame) pipelined with `COPROC_FLAG_NO_ACK` during active scanout.
- **Graphics (STIC AY-3-8900)**: Native GPU opcode `COPROC_FB_OP_STIC` rendering `160x192` 16-color packed 4bpp frames (Color Stack, Colored Squares, FG/BG modes, fine X/Y scroll, border extension, all 8 hardware MOBs with scaling/flip/priority, and hardware collision latch `$0018-$001F`).
- **Display**: Custom `160x208` 16-color 4bpp SPI-RAM video mode (`videoModeIntv`, exact 1,820 clocks/scanline, authentic Mattel Intellivision 16-color RGB332 palette, `160x192` game + 16-line HUD).
- **Sound (AY-3-8914 PSG)**: 3 tone channels + 17-bit LFSR noise + 16-shape hardware envelope generator mapped to the Coprocessor APU and streamed at 15,734 Hz via `FAST16` 4-bit ADPCM into UNOS double-buffered HSync PCM audio.
- **ROMs & Homebrew**:
  - Automatically loads `EXEC.BIN` and `GROM.BIN` from SD if present; falls back to built-in clean-room Mini-EXEC + 2 KiB GROM.
  - Targets a compact 34 KiB arena with a 16 KiB zero-latency RAM cartridge slot (covering 4K-word & 8K-word classic Intellivision games), with automatic fallback to a 20 KiB arena + ESP8266 SPI Flash cartridge mapping (`COPROC_MAP_FLASH_RO`) for tight physical ESP8266 DRAM or >16 KiB cartridges.
  - Supports `.BIN` / `.INT` flat big-endian cartridges and `.ROM` Intellicart segmented cartridges via the built-in 3-tab browser (`SELECT`, switch tabs with `L`/`R` or `LEFT`/`RIGHT`):
    - **`SD`**: Browse local SD cartridges (`A` = Play solo, `X` = Load & Host 2P room).
    - **`PUBLIC`**: Browse and download public Intellivision homebrews directly from the UzeNet Emulator Hub (`uzenet-emunet`, platform `intv`) — auto-opens when no SD ROMs are found.
    - **`NET2P`**: Join open 2-player rooms (`A` = Join, `X` = Host loaded ROM, `Y` = Refresh). If a joining Client lacks a CRC32-matching ROM locally, the Host automatically streams its loaded cartridge (from SPI RAM Bank 1) to the Client before starting 30 Hz pipelined 2-player lockstep (`P1` = `$01FF`, `P2` = `$01FE`).
  - Bundles **Astro Blaster** (`ASTROBL.BIN`, 1P arcade shooter) and **Star Duel 2P** (`STARDUEL.BIN`, 2-player arena duel), both original 100% CP1610 homebrews.

## Controls
- **D-Pad**: Intellivision 8-way Disc
- **A / B / X**: Top / Lower-Left / Lower-Right Action Buttons
- **Start / Y / L / R**: Keypad `ENTER` / `1` / `CLEAR` / `0`
- **Select**: Open / close SD / Public / Netplay menu (leaves active 2P match)
